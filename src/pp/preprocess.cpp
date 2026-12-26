// Translation phase 4. Mirrors formal/Cxx/PP/Macro.lean, Cond.lean and Directive.lean.
#include <stdarg.h>
#include <sys/stat.h>

#include "../lex/literal.h"
#include "pp.h"

namespace pp {
namespace {

using Toks = Vec<Token>;

struct Span {
  const Token* p;
  u32 n;
  const Token& operator[](u32 i) const { return p[i]; }
};
Span span(const Toks& v, u32 from = 0) { return {v.p + from, v.n - from}; }
Span sub(Span s, u32 from) { return {s.p + from, s.n - from}; }
Span sub(Span s, u32 from, u32 to) { return {s.p + from, to - from}; }

struct Macro {
  bool funLike, variadic;
  Vec<Str> params;
  Str vaName;
  Toks body;
};

// Output of argument substitution: a token, or a `##` that came from the replacement
// list itself (not from an argument).
struct Item {
  Token tok;
  bool paste;
};

// One #if section.
struct Frame {
  bool parentActive, taken, active, sawElse;
};

struct FileCtx {
  Str shown;  // the name __FILE__ reports
  Str path;   // canonical path
  u32 dirIdx; // where in the search list it was found, for #include_next
  u32 frameDepth;
  Origin origin;  // whose file it is: every token lexed from it has this origin
};

// The headers of the standard library (Directive.lean, `libraryHeaders`): the C++ library headers
// ([headers]/2), the C++ headers for C library facilities ([headers]/3) and the C headers
// ([support.c.headers.general]/1).
const char* const kLibraryHeaders[] = {
    "algorithm", "any", "array", "atomic", "barrier", "bit", "bitset", "charconv", "chrono", "compare",
    "complex", "concepts", "condition_variable", "contracts", "coroutine", "debugging", "deque",
    "exception", "execution", "expected", "filesystem", "flat_map", "flat_set", "format", "forward_list",
    "fstream", "functional", "future", "generator", "hazard_pointer", "hive", "initializer_list",
    "inplace_vector", "iomanip", "ios", "iosfwd", "iostream", "istream", "iterator", "latch", "limits",
    "linalg", "list", "locale", "map", "mdspan", "memory", "memory_resource", "meta", "mutex", "new",
    "numbers", "numeric", "optional", "ostream", "print", "queue", "random", "ranges", "ratio", "rcu",
    "regex", "scoped_allocator", "semaphore", "set", "shared_mutex", "simd", "source_location", "span",
    "spanstream", "sstream", "stack", "stacktrace", "stdexcept", "stdfloat", "stop_token", "streambuf",
    "string", "string_view", "syncstream", "system_error", "text_encoding", "thread", "tuple",
    "type_traits", "typeindex", "typeinfo", "unordered_map", "unordered_set", "utility", "valarray",
    "variant", "vector", "version",
    "cassert", "cctype", "cerrno", "cfenv", "cfloat", "cinttypes", "climits", "clocale", "cmath",
    "csetjmp", "csignal", "cstdarg", "cstddef", "cstdint", "cstdio", "cstdlib", "cstring", "ctime",
    "cuchar", "cwchar", "cwctype",
    "assert.h", "complex.h", "ctype.h", "errno.h", "fenv.h", "float.h", "inttypes.h", "iso646.h",
    "limits.h", "locale.h", "math.h", "setjmp.h", "signal.h", "stdalign.h", "stdarg.h", "stdatomic.h",
    "stdbit.h", "stdbool.h", "stdckdint.h", "stddef.h", "stdint.h", "stdio.h", "stdlib.h", "string.h",
    "tgmath.h", "time.h", "uchar.h", "wchar.h", "wctype.h"};

template <u32 N>
bool oneOf(Str s, const char* const (&list)[N]) {
  for (const char* e : list)
    if (s == Str(e)) return true;
  return false;
}

const char* const kReserved[] = {"defined",       "__VA_ARGS__", "__VA_OPT__",
                                 "__has_include", "__has_embed", "__has_cpp_attribute"};
// [lex.key], without the alternative tokens, which are not identifiers.
const char* const kKeywords[] = {
    "alignas",      "alignof",     "asm",           "auto",          "bool",
    "break",        "case",        "catch",         "char",          "char16_t",
    "char32_t",     "char8_t",     "class",         "co_await",      "co_return",
    "co_yield",     "concept",     "const",         "const_cast",    "consteval",
    "constexpr",    "constinit",   "continue",      "contract_assert", "decltype",
    "default",      "delete",      "do",            "double",        "dynamic_cast",
    "else",         "enum",        "explicit",      "export",        "extern",
    "false",        "float",       "for",           "friend",        "goto",
    "if",           "inline",      "int",           "long",          "mutable",
    "namespace",    "new",         "noexcept",      "nullptr",       "operator",
    "private",      "protected",   "public",        "register",      "reinterpret_cast",
    "requires",     "return",      "short",         "signed",        "sizeof",
    "static",       "static_assert", "static_cast", "struct",        "switch",
    "template",     "this",        "thread_local",  "throw",         "true",
    "try",          "typedef",     "typeid",        "typename",      "union",
    "unsigned",     "using",       "virtual",       "void",          "volatile",
    "wchar_t",      "while"};
// The identifiers with special meaning ([lex.name]) and the attribute-tokens of [dcl.attr].
const char* const kSpecial[] = {"final",     "import",       "module",            "override",
                                "post",      "pre",          "assume",            "deprecated",
                                "fallthrough", "indeterminate", "likely",         "maybe_unused",
                                "no_unique_address", "nodiscard", "noreturn",     "unlikely"};

// [cpp.replace.general]/9
bool forbiddenMacroName(Str name, bool funLike) {
  return (oneOf(name, kKeywords) || oneOf(name, kSpecial)) &&
         !(funLike && (name == Str("likely") || name == Str("unlikely")));
}

struct PP {
  const Config& cfg;
  const Dialect& d;
  Arena& arena;
  bool ok = true;
  char err[600];

  StrMap<Macro*> macros;
  StrMap<Vec<Macro*>*> saved;  // #pragma push_macro
  StrMap<bool> once;
  Vec<Frame> frames;
  Vec<FileCtx> files;
  Toks out;
  bool afterPragma = false;  // the last output line is a pragma

  // Hide sets: sorted lists of symbol ids, interned. Id 0 is the empty set.
  StrMap<u32> symbols;
  u32 symbolCount = 0;
  Vec<u32> hsPool, hsOff, hsLen;
  StrMap<u32> hsIndex;

  PP(const Config& c, Arena& a) : cfg(c), d(c.dialect), arena(a) {
    err[0] = 0;
    hsOff.push(0);
    hsLen.push(0);
  }

  bool fail(const char* fmt, ...) {
    if (ok) {
      va_list ap;
      va_start(ap, fmt);
      vsnprintf(err, sizeof err, fmt, ap);
      va_end(ap);
      ok = false;
    }
    return false;
  }

  Str copy(Str s) { return arena.copy(s.p, s.n); }
  Str concat(Str a, Str b) {
    char* p = arena.alloc(a.n + b.n);
    memcpy(p, a.p, a.n);
    memcpy(p + a.n, b.p, b.n);
    return Str(p, a.n + b.n);
  }
  Str number(u64 n) {
    char buf[32];
    int len = snprintf(buf, sizeof buf, "%llu", static_cast<unsigned long long>(n));
    return arena.copy(buf, static_cast<u32>(len));
  }

  // ---- hide sets -----------------------------------------------------------------

  u32 symbol(Str name) {
    if (u32* id = symbols.find(name)) return *id;
    symbols.put(copy(name), ++symbolCount);
    return symbolCount;
  }
  u32 hsIntern(const u32* ids, u32 n) {
    if (n == 0) return 0;
    Str key(reinterpret_cast<const char*>(ids), n * 4);
    if (u32* id = hsIndex.find(key)) return *id;
    u32 off = hsPool.n;
    for (u32 i = 0; i < n; i++) hsPool.push(ids[i]);
    hsOff.push(off);
    hsLen.push(n);
    hsIndex.put(arena.copy(key.p, key.n), hsOff.n - 1);
    return hsOff.n - 1;
  }
  bool hsHas(u32 hs, u32 sym) const {
    for (u32 i = 0; i < hsLen[hs]; i++)
      if (hsPool[hsOff[hs] + i] == sym) return true;
    return false;
  }
  u32 hsUnion(u32 a, u32 b) {
    if (a == b || b == 0) return a;
    if (a == 0) return b;
    Vec<u32> r;
    u32 i = 0, j = 0, na = hsLen[a], nb = hsLen[b];
    while (i < na || j < nb) {
      u32 x = i < na ? hsPool[hsOff[a] + i] : 0xffffffffu;
      u32 y = j < nb ? hsPool[hsOff[b] + j] : 0xffffffffu;
      if (x == y) { r.push(x); i++; j++; }
      else if (x < y) { r.push(x); i++; }
      else { r.push(y); j++; }
    }
    u32 id = hsIntern(r.p, r.n);
    free(r.p);
    return id;
  }
  u32 hsInter(u32 a, u32 b) {
    if (a == b) return a;
    Vec<u32> r;
    for (u32 i = 0; i < hsLen[a]; i++)
      if (hsHas(b, hsPool[hsOff[a] + i])) r.push(hsPool[hsOff[a] + i]);
    u32 id = hsIntern(r.p, r.n);
    free(r.p);
    return id;
  }
  u32 hsWith(u32 hs, Str name) {
    u32 s = symbol(name);
    return hsUnion(hs, hsIntern(&s, 1));
  }

  // ---- queries about names -------------------------------------------------------

  bool absent(Str n) const { return cfg.absent.find(n) != nullptr; }
  // A function-like query answered from the input table: __has_cpp_attribute
  // ([cpp.cond]/5) and the dialect's own.
  bool isFeature(Str n) const {
    bool q = n == Str("__has_cpp_attribute");
    for (const char* const* p = d.queries; !q && p && *p; p++) q = n == Str(*p);
    return q && !absent(n);
  }
  bool isBuiltin(Str n) const {
    static const char* const names[] = {"__has_include", "__has_embed", "__FILE__", "__LINE__"};
    return (isFeature(n) || oneOf(n, names) || (d.includeNext && n == Str("__has_include_next"))) &&
           !absent(n);
  }
  Macro* macro(Str n) const {
    Macro** m = macros.find(n);
    return m ? *m : nullptr;
  }
  bool isDefined(Str n) const { return macro(n) || isBuiltin(n); }

  // ---- macro replacement: [cpp.replace], [cpp.subst], [cpp.stringize], [cpp.concat] ----

  static void setLead(Toks& v, u32 from, bool ws, bool nl, u32 line) {
    if (v.n > from) {
      v[from].ws = ws;
      v[from].nl = nl;
      v[from].line = line;
    }
  }

  // [cpp.stringize]/2
  Token stringize(Span ts) {
    Vec<char> s;
    s.push('"');
    bool first = true;
    for (u32 i = 0; i < ts.n; i++) {
      const Token& t = ts[i];
      if (t.kind == Kind::Placemarker) continue;
      if (!first && (t.ws || t.nl)) s.push(' ');
      first = false;
      bool lit = t.kind == Kind::StrLit || t.kind == Kind::CharLit || t.kind == Kind::HeaderName;
      for (u32 k = 0; k < t.text.n; k++) {
        char ch = t.text[k];
        if (lit && (ch == '"' || ch == '\\')) { s.push('\\'); s.push(ch); }
        else if (lit && ch == '\n') { s.push('\\'); s.push('n'); }
        else s.push(ch);
      }
    }
    s.push('"');
    Token r{Kind::StrLit, false, false, 0, arena.copy(s.p, s.n), 0, false};
    free(s.p);
    return r;
  }

  // [cpp.concat]/3. The hide set of the result is the intersection (Prosser's glue).
  bool paste(const Token& a, const Token& b, Token& r) {
    if (a.kind == Kind::Placemarker) {
      r = b;
      r.ws = a.ws;
      r.nl = a.nl;
      return true;
    }
    if (b.kind == Kind::Placemarker) {
      r = a;
      return true;
    }
    LexResult lr = lex(d, concat(a.text, b.text), arena);
    bool one = lr.ok && lr.tokens.n == 1;
    if (one) {
      r = lr.tokens[0];
      r.ws = a.ws;
      r.nl = a.nl;
      r.line = a.line;
      r.hide = hsInter(a.hide, b.hide);
    }
    free(lr.tokens.p);
    if (!one)
      return fail("line %u: pasting '%.*s' and '%.*s' does not give a valid preprocessing token",
                  a.line, a.text.n, a.text.p, b.text.n, b.text.p);
    return true;
  }

  // [cpp.concat]/3, left to right.
  bool applyPastes(const Vec<Item>& items, Toks& r) {
    for (u32 i = 0; i < items.n; i++) {
      if (!items[i].paste) {
        r.push(items[i].tok);
      } else if (i + 1 < items.n && !items[i + 1].paste && r.n > 0) {
        Token p;
        if (!paste(r[r.n - 1], items[i + 1].tok, p)) return false;
        r[r.n - 1] = p;
        i++;
      } else {
        return fail("'##' at the edge of a replacement list");
      }
    }
    return true;
  }

  // Index of the parameter `t` names, or -1. The variable arguments come last.
  static int paramIndex(const Macro& m, const Token& t) {
    if (t.kind != Kind::Ident) return -1;
    if (m.variadic && t.text == m.vaName) return static_cast<int>(m.params.n);
    for (u32 i = 0; i < m.params.n; i++)
      if (m.params[i] == t.text) return static_cast<int>(i);
    return -1;
  }

  // Index of the `)` matching an already consumed `(`, or ts.n.
  static u32 balanced(Span ts) {
    u32 depth = 0;
    for (u32 i = 0; i < ts.n; i++) {
      if (ts[i].isPunct("(")) depth++;
      else if (ts[i].isPunct(")")) {
        if (depth == 0) return i;
        depth--;
      }
    }
    return ts.n;
  }

  struct Args {
    Vec<Toks> raw;      // as written
    Vec<Toks> exp;      // completely macro-replaced
    Vec<bool> expOk;    // an error there surfaces only if that form is used
    Vec<Str> expErr;
  };

  static void pushLead(Vec<Item>& acc, Span ts, bool ws, u32 line) {
    for (u32 i = 0; i < ts.n; i++) {
      Token t = ts[i];
      if (i == 0) {
        t.ws = ws;
        t.nl = false;
        t.line = line;
      }
      acc.push({t, false});
    }
  }

  bool expArg(const Args& a, u32 i, Span& r) {
    static const Token none{};
    if (i >= a.exp.n) {
      r = {&none, 0};
      return true;
    }
    if (!a.expOk[i]) return fail("%.*s", a.expErr[i].n, a.expErr[i].p);
    r = span(a.exp[i]);
    return true;
  }
  static Span rawArg(const Args& a, u32 i) {
    static const Token none{};
    return i < a.raw.n ? span(a.raw[i]) : Span{&none, 0};
  }

  Token placemarker() { return Token{Kind::Placemarker, false, false, 0, Str("", 0), 0, false}; }

  // [cpp.subst]/3: the tokens a va-opt-replacement stands for.
  bool vaOpt(const Macro& m, const Args& a, Span inner, Toks& r) {
    Span va;
    if (!expArg(a, m.params.n, va)) return false;
    if (va.n == 0) {
      r.push(placemarker());
      return true;
    }
    Vec<Item> items;
    bool good = substBody(m, a, inner, items) && applyPastes(items, r);
    free(items.p);
    if (good && r.n == 0) r.push(placemarker());
    return good;
  }

  // Argument substitution, [cpp.subst].
  bool substBody(const Macro& m, const Args& a, Span body, Vec<Item>& acc) {
    bool prevPaste = false;
    for (u32 i = 0; i < body.n;) {
      const Token& t = body[i];
      bool hasNext = i + 1 < body.n;
      if (t.isHash() && m.funLike) {
        // [cpp.stringize]/1
        if (!hasNext) return fail("'#' is not followed by a macro parameter");
        const Token& p = body[i + 1];
        if (m.variadic && p.isIdent("__VA_OPT__")) {
          if (i + 2 >= body.n || !body[i + 2].isPunct("("))
            return fail("'__VA_OPT__' must be followed by '('");
          Span after = sub(body, i + 3);
          u32 close = balanced(after);
          if (close == after.n) return fail("'__VA_OPT__' without a closing ')'");
          Toks r;
          if (!vaOpt(m, a, sub(after, 0, close), r)) return false;
          Token s = stringize(span(r));
          free(r.p);
          s.ws = t.ws;
          acc.push({s, false});
          i += 3 + close + 1;
        } else {
          int idx = paramIndex(m, p);
          if (idx < 0) return fail("'#' is not followed by a macro parameter");
          Token s = stringize(rawArg(a, static_cast<u32>(idx)));
          s.ws = t.ws;
          acc.push({s, false});
          i += 2;
        }
        prevPaste = false;
      } else if (t.isHashHash()) {
        acc.push({t, true});
        prevPaste = true;
        i++;
      } else if (m.variadic && t.isIdent("__VA_OPT__")) {
        if (!hasNext || !body[i + 1].isPunct("(")) return fail("'__VA_OPT__' must be followed by '('");
        Span after = sub(body, i + 2);
        u32 close = balanced(after);
        if (close == after.n) return fail("'__VA_OPT__' without a closing ')'");
        Toks r;
        if (!vaOpt(m, a, sub(after, 0, close), r)) return false;
        pushLead(acc, span(r), t.ws, t.line);
        free(r.p);
        i += 2 + close + 1;
        prevPaste = false;
      } else if (d.commaElision && m.variadic && t.isPunct(",") && i + 2 < body.n &&
                 body[i + 1].isHashHash() &&
                 paramIndex(m, body[i + 2]) == static_cast<int>(m.params.n)) {
        // extension: `, ## __VA_ARGS__`
        Span va = rawArg(a, m.params.n);
        if (va.n != 0) {
          acc.push({t, false});
          pushLead(acc, va, true, t.line);
        }
        i += 3;
        prevPaste = false;
      } else {
        int idx = paramIndex(m, t);
        if (idx >= 0) {
          bool nextPaste = hasNext && body[i + 1].isHashHash();
          if (prevPaste || nextPaste) {
            // [cpp.concat]/2
            Span r = rawArg(a, static_cast<u32>(idx));
            Token pm = placemarker();
            if (r.n == 0) r = {&pm, 1};
            pushLead(acc, r, t.ws, t.line);
          } else {
            // [cpp.subst]/1
            Span r;
            if (!expArg(a, static_cast<u32>(idx), r)) return false;
            pushLead(acc, r, t.ws, t.line);
          }
        } else {
          acc.push({t, false});
        }
        prevPaste = false;
        i++;
      }
    }
    return true;
  }

  // The result of replacing one macro invocation, ready for rescanning.
  bool replacement(const Macro& m, const Args& a, u32 hide, bool ws, bool nl, u32 line, Origin origin, Toks& r) {
    Vec<Item> items;
    Toks pasted;
    bool good = substBody(m, a, span(m.body), items) && applyPastes(items, pasted);
    free(items.p);
    if (good) {
      for (u32 i = 0; i < pasted.n; i++) {
        if (pasted[i].kind == Kind::Placemarker) continue;
        Token t = pasted[i];
        t.hide = hsUnion(t.hide, hide);
        // the replacement's tokens have the invocation's line and origin
        t.line = line;
        t.origin = origin;
        r.push(t);
      }
      setLead(r, 0, ws, nl, line);
    }
    free(pasted.p);
    return good;
  }

  bool protectDefined = false;  // in #if: do not replace the operand of `defined`
  u64 steps = 0;

  // Rescanning with hide sets (Prosser's expand), [cpp.rescan].
  bool expand(Span input, Toks& result) {
    Toks stack;  // remaining tokens, next on top
    for (u32 i = input.n; i > 0; i--) stack.push(input[i - 1]);
    bool good = expandStack(stack, result);
    free(stack.p);
    return good;
  }

  bool expandStack(Toks& stack, Toks& result) {
    auto top = [&](u32 k) -> const Token& { return stack[stack.n - 1 - k]; };
    while (stack.n > 0) {
      if (++steps > cfg.stepLimit) return fail("macro expansion: limit exceeded");
      Token t = stack[--stack.n];
      if (t.isIdent("__LINE__")) {
        t.kind = Kind::Number;
        t.text = number(t.line);
        result.push(t);
        continue;
      }
      if (protectDefined && t.isIdent("defined") && stack.n >= 1 && top(0).kind == Kind::Ident) {
        result.push(t);
        result.push(stack[--stack.n]);
        continue;
      }
      if (protectDefined && t.isIdent("defined") && stack.n >= 3 && top(0).isPunct("(") &&
          top(1).kind == Kind::Ident && top(2).isPunct(")")) {
        result.push(t);
        for (int k = 0; k < 3; k++) result.push(stack[--stack.n]);
        continue;
      }
      if (t.isIdent("__FILE__")) {
        Str f = files.n ? files[files.n - 1].shown : Str("");
        Vec<char> s;
        s.push('"');
        for (u32 k = 0; k < f.n; k++) {
          if (f[k] == '"' || f[k] == '\\') s.push('\\');
          s.push(f[k]);
        }
        s.push('"');
        t.kind = Kind::StrLit;
        t.text = arena.copy(s.p, s.n);
        free(s.p);
        result.push(t);
        continue;
      }
      if (t.kind == Kind::Ident && isFeature(t.text) && stack.n >= 1 && top(0).isPunct("(")) {
        // find the matching ')' below the '(' on the stack
        u32 depth = 0, k = 1;
        bool found = false;
        for (; k < stack.n; k++) {
          const Token& u = top(k);
          if (u.isPunct("(")) depth++;
          else if (u.isPunct(")")) {
            if (depth == 0) { found = true; break; }
            depth--;
          }
        }
        if (!found) return fail("line %u: unterminated %.*s", t.line, t.text.n, t.text.p);
        Vec<char> key;
        for (u32 c = 0; c < t.text.n; c++) key.push(t.text[c]);
        key.push('(');
        for (u32 j = 1; j < k; j++) {
          const Token& u = top(j);
          for (u32 c = 0; c < u.text.n; c++) key.push(u.text[c]);
        }
        key.push(')');
        Str* v = cfg.answers.find(Str(key.p, key.n));
        if (!v) {
          fail("no answer recorded for %.*s", key.n, key.p);
          free(key.p);
          return false;
        }
        free(key.p);
        stack.n -= k + 1;
        t.kind = Kind::Number;
        t.text = *v;
        result.push(t);
        continue;
      }
      if (t.kind == Kind::Ident && !hsHas(t.hide, symbol(t.text))) {
        Macro* m = macro(t.text);
        if (!m) {
          result.push(t);
          continue;
        }
        Toks rep;
        if (!m->funLike) {
          Args none;
          if (!replacement(*m, none, hsWith(t.hide, t.text), t.ws, t.nl, t.line, t.origin, rep)) return false;
        } else {
          if (stack.n == 0 || !top(0).isPunct("(")) {
            result.push(t);
            continue;
          }
          // The arguments, [cpp.replace.general]/14.
          Vec<Toks> args;
          Toks commas, cur;
          u32 depth = 0, k = 1;
          bool found = false;
          Token rp{};
          for (; k < stack.n; k++) {
            const Token& u = top(k);
            if (u.isPunct("(")) { depth++; cur.push(u); }
            else if (u.isPunct(")")) {
              if (depth == 0) { found = true; rp = u; break; }
              depth--;
              cur.push(u);
            } else if (u.isPunct(",") && depth == 0) {
              args.push(cur);
              cur = Toks();
              commas.push(u);
            } else cur.push(u);
          }
          if (!found)
            return fail("line %u: unterminated invocation of macro '%.*s'", t.line, t.text.n, t.text.p);
          args.push(cur);
          stack.n -= k + 1;
          // Inside an argument, new-line is ordinary whitespace ([cpp.replace.general]/13).
          for (u32 i = 0; i < args.n; i++)
            for (u32 j = 0; j < args[i].n; j++) {
              args[i][j].ws = args[i][j].ws || args[i][j].nl;
              args[i][j].nl = false;
            }
          // Match arguments to parameters, [cpp.replace.general]/5 and /16.
          Args a;
          u32 n = m->params.n;
          u32 given = args.n;
          if (n == 0 && !m->variadic && args.n == 1 && args[0].n == 0) given = 0;
          auto joinVar = [&](u32 from) {
            Toks v;
            for (u32 i = from; i < args.n; i++) {
              for (u32 j = 0; j < args[i].n; j++) v.push(args[i][j]);
              if (i + 1 < args.n && i < commas.n) v.push(commas[i]);
            }
            return v;
          };
          if (!m->variadic) {
            if (given != n)
              return fail("macro '%.*s' takes %u argument(s), %u given", t.text.n, t.text.p, n, given);
            for (u32 i = 0; i < given; i++) a.raw.push(args[i]);
          } else if (n == 0) {
            a.raw.push(joinVar(0));
          } else if (args.n < n) {
            return fail("macro '%.*s' takes at least %u argument(s), %u given", t.text.n, t.text.p, n,
                        args.n);
          } else {
            for (u32 i = 0; i < n; i++) a.raw.push(args[i]);
            a.raw.push(joinVar(n));
          }
          // Each argument completely macro-replaced, as if it were the rest of the file.
          for (u32 i = 0; i < a.raw.n; i++) {
            Toks e;
            bool savedOk = ok;
            bool good = expand(span(a.raw[i]), e);
            a.exp.push(e);
            a.expOk.push(good);
            a.expErr.push(good ? Str("") : copy(Str(err)));
            if (!good) ok = savedOk;
          }
          // [cpp.predefined]/1 does not say which line of a multi-line invocation.
          u32 line = d.lineAtCloseParen ? rp.line : t.line;
          u32 hide = hsWith(hsInter(t.hide, rp.hide), t.text);
          if (!replacement(*m, a, hide, t.ws, t.nl, line, t.origin, rep)) return false;
        }
        for (u32 i = rep.n; i > 0; i--) stack.push(rep[i - 1]);
        free(rep.p);
        continue;
      }
      result.push(t);
    }
    return true;
  }

  // ---- #if: [cpp.cond] -------------------------------------------------------------

  // A value of type intmax_t or uintmax_t ([cpp.cond]/13). Policy: 64 bits.
  struct V {
    u64 v;   // two's complement bits
    bool u;
  };
  struct Node {
    u8 kind;  // 0 literal, 1 unary, 2 binary, 3 conditional
    Str op;
    V lit;
    u32 a, b, c;
  };
  Vec<Node> nodes;
  Span ct;   // tokens of the controlling expression
  u32 cpos;

  static bool cmpOrLogic(Str op) {
    static const char* const ops[] = {"||", "&&", "==", "!=", "<", ">", "<=", ">="};
    return oneOf(op, ops);
  }
  bool unsignedTy(u32 n) const {
    const Node& e = nodes[n];
    switch (e.kind) {
      case 0: return e.lit.u;
      case 1: return e.op == Str("!") ? false : unsignedTy(e.a);
      case 2:
        if (cmpOrLogic(e.op)) return false;
        if (e.op == Str("<<") || e.op == Str(">>")) return unsignedTy(e.a);
        return unsignedTy(e.a) || unsignedTy(e.b);
      default: return unsignedTy(e.b) || unsignedTy(e.c);
    }
  }

  static const u64 kMinS = 0x8000000000000000ull;
  static bool neg(u64 x) { return (x >> 63) != 0; }

  // Signed overflow is undefined, so the expression is not constant ([expr.const.core]);
  // the extension wraps.
  bool overflow(V& r) {
    if (d.overflowWraps) return true;
    (void)r;
    return fail("#if: signed overflow");
  }

  bool arith(Str op, V a, V b, V& r) {
    u64 x = a.v, y = b.v;
    bool uns = a.u || b.u;
    r.u = uns;
    auto boolean = [&](bool v) { r = V{v ? 1ull : 0ull, false}; return true; };
    if (op == Str("==")) return boolean(x == y);
    if (op == Str("!=")) return boolean(x != y);
    if (op == Str("&")) { r.v = x & y; return true; }
    if (op == Str("|")) { r.v = x | y; return true; }
    if (op == Str("^")) { r.v = x ^ y; return true; }
    if (uns) {
      if (op == Str("+")) { r.v = x + y; return true; }
      if (op == Str("-")) { r.v = x - y; return true; }
      if (op == Str("*")) { r.v = x * y; return true; }
      if (op == Str("/") || op == Str("%")) {
        if (y == 0) return fail("#if: division by zero");
        r.v = op == Str("/") ? x / y : x % y;
        return true;
      }
      if (op == Str("<")) return boolean(x < y);
      if (op == Str(">")) return boolean(x > y);
      if (op == Str("<=")) return boolean(x <= y);
      if (op == Str(">=")) return boolean(x >= y);
    } else {
      bool sx = neg(x), sy = neg(y);
      if (op == Str("+")) {
        r.v = x + y;
        if (sx == sy && neg(r.v) != sx) return overflow(r);
        return true;
      }
      if (op == Str("-")) {
        r.v = x - y;
        if (sx != sy && neg(r.v) != sx) return overflow(r);
        return true;
      }
      if (op == Str("*")) {
        r.v = x * y;
        u64 ax = sx ? 0 - x : x, ay = sy ? 0 - y : y;
        bool big = ax != 0 && ay > 0xffffffffffffffffull / ax;
        u64 mag = ax * ay;
        bool rneg = sx != sy;
        if (big || (rneg ? mag > kMinS : mag > kMinS - 1)) return overflow(r);
        return true;
      }
      if (op == Str("/") || op == Str("%")) {
        if (y == 0) return fail("#if: division by zero");
        if (x == kMinS && y == 0xffffffffffffffffull) {
          if (!d.overflowWraps) return fail("#if: signed overflow");
          r.v = op == Str("/") ? kMinS : 0;
          return true;
        }
        u64 ax = sx ? 0 - x : x, ay = sy ? 0 - y : y;
        if (op == Str("/")) {
          u64 q = ax / ay;
          r.v = sx != sy ? 0 - q : q;
        } else {
          u64 m = ax % ay;
          r.v = sx ? 0 - m : m;
        }
        return true;
      }
      bool lt = sx != sy ? sx : x < y;
      if (op == Str("<")) return boolean(lt);
      if (op == Str(">")) return boolean(!lt && x != y);
      if (op == Str("<=")) return boolean(lt || x == y);
      if (op == Str(">=")) return boolean(!lt);
    }
    return fail("#if: unknown operator '%.*s'", op.n, op.p);
  }

  // [expr.shift]: the count must be in range; a signed left shift is modulo 2^64.
  bool shift(Str op, V a, V b, V& r) {
    if ((!b.u && neg(b.v)) || b.v >= 64) return fail("#if: shift count out of range");
    u32 n = static_cast<u32>(b.v);
    r.u = a.u;
    if (op == Str("<<")) r.v = a.v << n;
    else if (a.u || !neg(a.v)) r.v = a.v >> n;
    else r.v = n == 0 ? a.v : ((a.v >> n) | (0xffffffffffffffffull << (64 - n)));
    return true;
  }

  bool eval(u32 n, V& r) {
    const Node e = nodes[n];
    if (e.kind == 0) {
      r = e.lit;
      return true;
    }
    if (e.kind == 1) {
      V a;
      if (!eval(e.a, a)) return false;
      if (e.op == Str("!")) r = V{a.v == 0 ? 1ull : 0ull, false};
      else if (e.op == Str("+")) r = a;
      else if (e.op == Str("-")) {
        r = V{0 - a.v, a.u};
        if (!a.u && a.v == kMinS) return overflow(r);
      } else if (e.op == Str("~")) r = V{~a.v, a.u};
      else return fail("#if: unknown operator");
      return true;
    }
    if (e.kind == 2) {
      V a, b;
      if (!eval(e.a, a)) return false;
      if (e.op == Str("&&") || e.op == Str("||")) {
        bool isAnd = e.op == Str("&&");
        if ((a.v == 0) == isAnd) {
          r = V{isAnd ? 0ull : 1ull, false};
          return true;
        }
        if (!eval(e.b, b)) return false;
        r = V{b.v != 0 ? 1ull : 0ull, false};
        return true;
      }
      if (!eval(e.b, b)) return false;
      if (e.op == Str("<<") || e.op == Str(">>")) return shift(e.op, a, b, r);
      return arith(e.op, a, b, r);
    }
    V c;
    if (!eval(e.a, c)) return false;
    if (!eval(c.v != 0 ? e.b : e.c, r)) return false;
    if (unsignedTy(e.b) || unsignedTy(e.c)) r.u = true;
    return true;
  }

  // Literals mean what [lex.icon] and [lex.ccon] say; [cpp.cond]/13 only makes every
  // integer type act as intmax_t or uintmax_t.
  bool intLit(Str text, V& r) {
    Target cond;
    cond.intBits = cond.longBits = cond.llongBits = 64;
    lex::IntLit l;
    const char* e = nullptr;
    lex::Parse p = lex::integerLiteral(cond, d, text, l, e);
    if (p == lex::Parse::NotThis) return fail("#if: '%.*s' is not an integer literal", text.n, text.p);
    if (p == lex::Parse::Error) return fail("#if: %s", e);
    // a 128-bit literal (an extension) is unsigned here, as it does not fit intmax_t
    r = V{l.value.low64(), !(isSigned(l.type) && l.type != IntType::Int128)};
    l.value.release();
    return true;
  }

  bool charLit(Str text, V& r) {
    Target t;
    lex::CharLit c;
    Str suffix;
    if (const char* e = lex::charLiteral(t, d, text, c, suffix)) return fail("#if: %s", e);
    if (suffix.n != 0) return fail("#if: user-defined literal %.*s", text.n, text.p);
    bool uns = !c.multi && (c.kind == lex::CharKind::Utf8 || c.kind == lex::CharKind::Utf16 ||
                            c.kind == lex::CharKind::Utf32 || (c.kind == lex::CharKind::Wide && !t.wcharSigned));
    r = V{static_cast<u64>(c.value), uns};
    return true;
  }

  static Str norm(Str s) {
    static const char* const alt[][2] = {{"and", "&&"}, {"or", "||"},     {"not", "!"},  {"compl", "~"},
                                         {"bitand", "&"}, {"bitor", "|"}, {"xor", "^"},  {"not_eq", "!="}};
    for (auto& a : alt)
      if (s == Str(a[0])) return Str(a[1]);
    return s;
  }

  u32 node(Node n) {
    nodes.push(n);
    return nodes.n - 1;
  }

  // Precedence levels follow [expr.log.or] down to [expr.mul].
  bool opAt(u32 lvl, Str& op) {
    static const char* const levels[10][5] = {
        {"||"}, {"&&"}, {"|"}, {"^"}, {"&"}, {"==", "!="}, {"<", ">", "<=", ">="},
        {"<<", ">>"}, {"+", "-"}, {"*", "/", "%"}};
    if (cpos >= ct.n || ct[cpos].kind != Kind::Punct) return false;
    Str o = norm(ct[cpos].text);
    for (const char* e : levels[lvl])
      if (e && o == Str(e)) {
        op = o;
        return true;
      }
    return false;
  }

  bool parseCond(u32& r) {
    u32 c;
    if (!parseBin(0, c)) return false;
    if (cpos < ct.n && ct[cpos].isPunct("?")) {
      cpos++;
      u32 a, b;
      if (!parseCond(a)) return false;
      if (cpos >= ct.n || !ct[cpos].isPunct(":")) return fail("#if: expected ':'");
      cpos++;
      if (!parseCond(b)) return false;
      r = node(Node{3, Str(""), V{0, false}, c, a, b});
      return true;
    }
    r = c;
    return true;
  }
  bool parseBin(u32 lvl, u32& r) {
    if (lvl >= 10) return parseUnary(r);
    u32 l;
    if (!parseBin(lvl + 1, l)) return false;
    Str op;
    while (opAt(lvl, op)) {
      cpos++;
      u32 rhs;
      if (!parseBin(lvl + 1, rhs)) return false;
      l = node(Node{2, op, V{0, false}, l, rhs, 0});
    }
    r = l;
    return true;
  }
  bool parseUnary(u32& r) {
    if (cpos >= ct.n) return fail("#if: expected an expression");
    const Token& t = ct[cpos];
    Str o = norm(t.text);
    static const char* const un[] = {"!", "~", "+", "-"};
    if (t.kind == Kind::Punct && oneOf(o, un)) {
      cpos++;
      u32 e;
      if (!parseUnary(e)) return false;
      r = node(Node{1, o, V{0, false}, e, 0, 0});
      return true;
    }
    if (t.isPunct("(")) {
      cpos++;
      if (!parseCond(r)) return false;
      if (cpos >= ct.n || !ct[cpos].isPunct(")")) return fail("#if: expected ')'");
      cpos++;
      return true;
    }
    V v;
    if (t.kind == Kind::Number) {
      if (!intLit(t.text, v)) return false;
    } else if (t.kind == Kind::CharLit) {
      if (!charLit(t.text, v)) return false;
    } else {
      return fail("#if: unexpected token '%.*s'", t.text.n, t.text.p);
    }
    cpos++;
    r = node(Node{0, Str(""), v, 0, 0, 0});
    return true;
  }

  // [cpp.cond]/1: `defined X` and `defined(X)`.
  bool replaceDefined(Span ts, Toks& r) {
    for (u32 i = 0; i < ts.n; i++) {
      const Token& t = ts[i];
      if (!t.isIdent("defined")) {
        r.push(t);
        continue;
      }
      const Token* name = nullptr;
      if (i + 1 < ts.n && ts[i + 1].kind == Kind::Ident) {
        name = &ts[i + 1];
        i += 1;
      } else if (i + 3 < ts.n && ts[i + 1].isPunct("(") && ts[i + 2].kind == Kind::Ident &&
                 ts[i + 3].isPunct(")")) {
        name = &ts[i + 2];
        i += 3;
      } else {
        return fail("#if: malformed 'defined'");
      }
      Token v = t;
      v.kind = Kind::Number;
      v.text = isDefined(name->text) ? Str("1") : Str("0");
      v.hide = 0;
      r.push(v);
    }
    return true;
  }

  // ---- files -----------------------------------------------------------------------

  // The canonical path of an existing regular file.
  bool resolve(Str p, Str& canonical) {
    char buf[4096], real[4096];
    if (p.n >= sizeof buf) return false;
    memcpy(buf, p.p, p.n);
    buf[p.n] = 0;
    struct stat st;
    if (stat(buf, &st) != 0 || !S_ISREG(st.st_mode)) return false;
    if (!realpath(buf, real)) return false;
    canonical = arena.copy(real, static_cast<u32>(strlen(real)));
    return true;
  }
  bool readFile(Str p, Str& out) {
    char buf[4096];
    if (p.n >= sizeof buf) return false;
    memcpy(buf, p.p, p.n);
    buf[p.n] = 0;
    FILE* f = fopen(buf, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* mem = arena.alloc(n > 0 ? static_cast<u32>(n) : 1);
    bool good = fread(mem, 1, static_cast<size_t>(n), f) == static_cast<size_t>(n);
    fclose(f);
    out = Str(mem, static_cast<u32>(n));
    return good;
  }
  static Str dirOf(Str path) {
    u32 i = path.n;
    while (i > 0 && path[i - 1] != '/') i--;
    if (i == 0) return Str(".");
    return Str(path.p, i - 1);
  }
  Str join(Str dir, Str name) {
    char* p = arena.alloc(dir.n + 1 + name.n);
    memcpy(p, dir.p, dir.n);
    p[dir.n] = '/';
    memcpy(p + dir.n + 1, name.p, name.n);
    return Str(p, dir.n + 1 + name.n);
  }

  struct Found {
    Str shown, path;
    u32 dirIdx;
    Origin origin;
  };

  // Search for a header, [cpp.include]/1, /2, /4, /5, with the origin of what it finds: the
  // implementation's from `implFrom` on, a file beside the including file of its origin (the main
  // file's the program's), anything else the program's.
  bool findHeader(Str name, bool angled, bool next, Found& f) {
    const FileCtx* cur = files.n ? &files[files.n - 1] : nullptr;
    if (name.n > 0 && name[0] == '/') {
      f.shown = name;
      f.dirIdx = 0;
      f.origin = Origin::Program;
      return resolve(name, f.path);
    }
    u32 from = 0;
    if (next) {
      // extension: continue after the directory of the current file
      from = cur ? cur->dirIdx + 1 : 0;
    } else if (!angled && cur) {
      f.shown = join(dirOf(cur->shown), name);
      f.dirIdx = cur->dirIdx;
      f.origin = cur->origin == Origin::Impl ? Origin::Impl : Origin::Program;
      if (resolve(f.shown, f.path)) return true;
    }
    for (u32 i = from; i < cfg.dirs.n; i++) {
      f.shown = join(cfg.dirs[i], name);
      f.dirIdx = i;
      f.origin = cfg.implFrom != ~0u && cfg.implFrom <= i ? Origin::Impl : Origin::Program;
      if (resolve(f.shown, f.path)) return true;
    }
    return false;
  }

  static Str strip(Str s) { return s.n >= 2 ? Str(s.p + 1, s.n - 2) : Str("", 0); }

  static bool directHeader(Span ts, Str& name, bool& angled) {
    if (ts.n != 1) return false;
    const Token& t = ts[0];
    if (t.kind == Kind::HeaderName) {
      name = strip(t.text);
      angled = t.text.n > 0 && t.text[0] == '<';
      return true;
    }
    if (t.kind == Kind::StrLit && t.text.n > 0 && t.text[0] == '"') {
      name = strip(t.text);
      angled = false;
      return true;
    }
    return false;
  }

  // Spelling of a header name given as `<` tokens `>`, [cpp.include]/4.
  bool angledSpelling(Span ts, Str& name) {
    if (ts.n < 2 || !ts[0].isPunct("<") || !ts[ts.n - 1].isPunct(">")) return false;
    Vec<char> s;
    for (u32 i = 1; i + 1 < ts.n; i++) {
      if (i > 1 && ts[i].ws) s.push(' ');
      for (u32 k = 0; k < ts[i].text.n; k++) s.push(ts[i].text[k]);
    }
    name = arena.copy(s.p, s.n);
    free(s.p);
    return true;
  }

  // The header named after #include.
  bool headerOf(Span ts, Str& name, bool& angled) {
    if (directHeader(ts, name, angled)) return true;
    Toks e;
    if (!expand(ts, e)) return false;
    bool good = directHeader(span(e), name, angled);
    if (!good && angledSpelling(span(e), name)) {
      angled = true;
      good = true;
    }
    free(e.p);
    return good || fail("#include: expected \"file\" or <file>");
  }

  // __has_include and __has_include_next, [cpp.cond]/4, after macro replacement.
  bool resolveHasInclude(Span ts, Toks& r) {
    for (u32 i = 0; i < ts.n; i++) {
      const Token& t = ts[i];
      bool next = d.includeNext && t.isIdent("__has_include_next");
      if (!t.isIdent("__has_include") && !next) {
        r.push(t);
        continue;
      }
      if (i + 1 >= ts.n || !ts[i + 1].isPunct("(")) return fail("#if: malformed __has_include");
      Span after = sub(ts, i + 2);
      u32 close = balanced(after);
      if (close == after.n) return fail("#if: malformed __has_include");
      Span inner = sub(after, 0, close);
      Str name;
      bool angled = false;
      if (!directHeader(inner, name, angled)) {
        if (!angledSpelling(inner, name)) return fail("#if: malformed __has_include");
        angled = true;
      }
      Found f;
      Token v = t;
      v.kind = Kind::Number;
      v.text = findHeader(name, angled, next, f) ? Str("1") : Str("0");
      r.push(v);
      i += 2 + close;
    }
    return true;
  }

  // [cpp.cond]/10 to /13.
  bool evalCondition(Span args, bool& value) {
    Toks a, b, c, e;
    bool good = replaceDefined(args, a);
    if (good) {
      protectDefined = d.definedAfterReplacement;
      good = expand(span(a), b);
      protectDefined = false;
    }
    if (good) {
      // A `defined` produced by replacement is ill-formed, no diagnostic required; the
      // strict reading rejects it and the extension evaluates it.
      if (d.definedAfterReplacement) good = replaceDefined(span(b), c);
      else {
        for (u32 i = 0; i < b.n; i++) {
          if (b[i].isIdent("defined")) good = fail("#if: 'defined' produced by macro replacement");
          c.push(b[i]);
        }
      }
    }
    if (good) good = resolveHasInclude(span(c), e);
    if (good) {
      // [cpp.cond]/12: remaining identifiers become 0, except true and false
      for (u32 i = 0; i < e.n; i++)
        if (e[i].kind == Kind::Ident) {
          e[i].text = e[i].text == Str("true") ? Str("1") : Str("0");
          e[i].kind = Kind::Number;
        }
      nodes.n = 0;
      ct = span(e);
      cpos = 0;
      u32 root;
      good = parseCond(root);
      if (good && cpos != ct.n) good = fail("#if: unexpected tokens after the expression");
      V v;
      if (good) good = eval(root, v);
      if (good) value = v.v != 0;
    }
    free(a.p); free(b.p); free(c.p); free(e.p);
    return good;
  }

  // ---- directives: [cpp.pre], [cpp.replace], [cpp.scope], [cpp.pragma] -----------------

  bool active() const { return frames.n == 0 || frames[frames.n - 1].active; }

  static bool edgePaste(Span body) {
    return body.n > 0 && (body[0].isHashHash() || body[body.n - 1].isHashHash());
  }

  // [cpp.replace.general]/6, [cpp.stringize]/1, [cpp.subst]/3.
  bool checkTokens(const Macro& m, bool top, Span ts) {
    for (u32 i = 0; i < ts.n; i++) {
      const Token& t = ts[i];
      if (((t.isIdent("__VA_ARGS__") && !d.vaArgsOutsideVariadic) || t.isIdent("__VA_OPT__")) &&
          !m.variadic)
        return fail("#define: '%.*s' in a macro without '...'", t.text.n, t.text.p);
      if (t.isIdent("__VA_OPT__") && !top) return fail("#define: nested '__VA_OPT__'");
      if (t.isHash() && m.funLike) {
        if (i + 1 >= ts.n) return fail("#define: '#' is not followed by a macro parameter");
        const Token& p = ts[i + 1];
        if (paramIndex(m, p) < 0 && !(m.variadic && p.isIdent("__VA_OPT__")))
          return fail("#define: '#' is not followed by a macro parameter");
      }
    }
    return true;
  }
  bool checkVaOpts(const Macro& m, Span ts) {
    for (u32 i = 0; i < ts.n; i++) {
      if (!ts[i].isIdent("__VA_OPT__")) continue;
      if (i + 1 >= ts.n || !ts[i + 1].isPunct("("))
        return fail("#define: '__VA_OPT__' must be followed by '('");
      Span after = sub(ts, i + 2);
      u32 close = balanced(after);
      if (close == after.n) return fail("#define: '__VA_OPT__' without a closing ')'");
      Span inner = sub(after, 0, close);
      if (edgePaste(inner)) return fail("#define: '##' at the edge of a '__VA_OPT__' group");
      if (!checkTokens(m, false, inner)) return false;
    }
    return true;
  }

  // [cpp.replace.general]/1
  static bool sameMacro(const Macro& a, const Macro& b) {
    if (a.funLike != b.funLike || a.variadic != b.variadic || a.params.n != b.params.n ||
        !(a.vaName == b.vaName) || a.body.n != b.body.n)
      return false;
    for (u32 i = 0; i < a.params.n; i++)
      if (!(a.params[i] == b.params[i])) return false;
    for (u32 i = 0; i < a.body.n; i++)
      if (!(a.body[i].text == b.body[i].text) || a.body[i].kind != b.body[i].kind ||
          a.body[i].ws != b.body[i].ws)
        return false;
    return true;
  }

  bool define(Span ts) {
    if (ts.n == 0) return fail("#define: missing macro name");
    const Token& name = ts[0];
    if (name.kind != Kind::Ident)
      return fail("#define: '%.*s' is not an identifier", name.text.n, name.text.p);
    if (oneOf(name.text, kReserved))
      return fail("#define: '%.*s' cannot be a macro name", name.text.n, name.text.p);
    Macro* m = static_cast<Macro*>(calloc(1, sizeof(Macro)));
    m->vaName = Str("__VA_ARGS__");
    u32 bodyFrom = 1;
    if (ts.n > 1 && ts[1].isPunct("(") && !ts[1].ws) {
      m->funLike = true;
      // Parameters of a function-like macro.
      u32 i = 2;
      bool done = false;
      while (!done) {
        if (i >= ts.n) return fail("#define: missing ')' in the parameter list");
        const Token& t = ts[i];
        if (t.isPunct(")") && m->params.n == 0) {
          i++;
          done = true;
        } else if (t.isPunct("...")) {
          if (i + 1 >= ts.n) return fail("#define: missing ')' in the parameter list");
          if (!ts[i + 1].isPunct(")")) return fail("#define: '...' must be the last parameter");
          m->variadic = true;
          i += 2;
          done = true;
        } else if (t.kind == Kind::Ident) {
          for (u32 k = 0; k < m->params.n; k++)
            if (m->params[k] == t.text)
              return fail("#define: duplicate parameter '%.*s'", t.text.n, t.text.p);  // /7
          if (oneOf(t.text, kReserved))
            return fail("#define: '%.*s' cannot be a parameter", t.text.n, t.text.p);
          if (i + 1 >= ts.n) return fail("#define: missing ')' in the parameter list");
          const Token& sep = ts[i + 1];
          if (sep.isPunct(")")) {
            m->params.push(t.text);
            i += 2;
            done = true;
          } else if (sep.isPunct("...") && d.namedVariadic) {
            // extension: named variable arguments, `name...`
            if (i + 2 >= ts.n) return fail("#define: missing ')' in the parameter list");
            if (!ts[i + 2].isPunct(")")) return fail("#define: '...' must be the last parameter");
            m->variadic = true;
            m->vaName = t.text;
            i += 3;
            done = true;
          } else if (sep.isPunct(",")) {
            if (i + 2 >= ts.n) return fail("#define: missing ')' in the parameter list");
            if (ts[i + 2].isPunct(")")) return fail("#define: expected a parameter name");
            m->params.push(t.text);
            i += 2;
          } else {
            return fail("#define: expected ',' or ')' in the parameter list");
          }
        } else {
          return fail("#define: expected a parameter name");
        }
      }
      bodyFrom = i;
    } else if (ts.n > 1 && !ts[1].ws && !d.noSpaceAfterMacroName) {
      // [cpp.replace.general]/4
      return fail("#define: whitespace is required after the macro name '%.*s'", name.text.n,
                  name.text.p);
    }
    for (u32 i = bodyFrom; i < ts.n; i++) {
      Token t = ts[i];
      t.nl = false;
      m->body.push(t);
    }
    setLead(m->body, 0, false, false, 0);
    if (!d.keywordMacro && forbiddenMacroName(name.text, m->funLike))
      return fail("#define: '%.*s' cannot be a macro name", name.text.n, name.text.p);  // /9
    Span body = span(m->body);
    if (edgePaste(body)) return fail("#define: '##' at the edge of a replacement list");
    if (!checkTokens(*m, true, body) || !checkVaOpts(*m, body)) return false;
    if (Macro* old = macro(name.text)) {
      // [cpp.replace.general]/2
      if (sameMacro(*old, *m)) return true;
      if (!d.redefinition)
        return fail("line %u: '%.*s' redefined with a different replacement list", name.line,
                    name.text.n, name.text.p);
    }
    macros.put(copy(name.text), m);
    return true;
  }

  // The single identifier a directive takes.
  bool oneIdent(Span ts, Str& name) {
    if (ts.n == 0 || ts[0].kind != Kind::Ident || (ts.n > 1 && !d.extraTokens))
      return fail("expected exactly one identifier");
    name = ts[0].text;
    return true;
  }

  void emitDirective(const Token& hash, Str word, Span args) {
    Token h = hash;
    h.nl = true;
    h.directive = true;
    out.push(h);
    Token w = hash;
    w.kind = Kind::Ident;
    w.text = word;
    w.nl = false;
    w.directive = true;
    out.push(w);
    for (u32 i = 0; i < args.n; i++) {
      Token a = args[i];
      a.directive = true;
      out.push(a);
    }
    afterPragma = true;
  }

  // #pragma. `once`, `push_macro`, `pop_macro` are implementation-defined behaviors of
  // some dialects; other pragmas pass through to the output ([cpp.pragma]).
  bool pragma(const Token& hash, Span ts) {
    if (ts.n == 0) return true;
    const Token& t = ts[0];
    if (d.pragmaOnce && t.isIdent("once") && ts.n == 1) {
      // whether the main file counts is implementation-defined
      if (files.n > 1 || (files.n == 1 && d.onceInMainFile)) once.put(files[files.n - 1].path, true);
      return true;
    }
    static const char* const quiet[] = {"system_header", "deprecated", "restrict_expansion", "final"};
    if (d.pragmaOnce && (t.isIdent("GCC") || t.isIdent("clang")) && ts.n > 1 &&
        ts[1].kind == Kind::Ident && oneOf(ts[1].text, quiet))
      return true;
    bool push = d.pragmaPushPopMacro && t.isIdent("push_macro");
    bool pop = d.pragmaPushPopMacro && t.isIdent("pop_macro");
    if (push || pop) {
      if (ts.n != 4 || !ts[1].isPunct("(") || ts[2].kind != Kind::StrLit || !ts[3].isPunct(")"))
        return fail("#pragma %s: expected (\"name\")", push ? "push_macro" : "pop_macro");
      Str n = copy(strip(ts[2].text));
      Vec<Macro*>** slot = saved.find(n);
      if (!slot) {
        saved.put(n, static_cast<Vec<Macro*>*>(calloc(1, sizeof(Vec<Macro*>))));
        slot = saved.find(n);
      }
      Vec<Macro*>& stack = **slot;
      if (push) {
        stack.push(macro(n));
      } else if (stack.n > 0) {
        Macro* m = stack[--stack.n];
        if (m) macros.put(n, m);
        else macros.erase(n);
      }
      return true;
    }
    emitDirective(hash, Str("pragma"), ts);
    return true;
  }

  // [cpp.pragma.op]: destringize the argument of _Pragma.
  Str destringize(Str s) {
    if (s.n > 0 && s[0] == 'L') s = Str(s.p + 1, s.n - 1);
    s = strip(s);
    char* p = arena.alloc(s.n ? s.n : 1);
    u32 n = 0;
    for (u32 i = 0; i < s.n; i++) {
      if (s[i] == '\\' && i + 1 < s.n && (s[i + 1] == '"' || s[i + 1] == '\\')) i++;
      p[n++] = s[i];
    }
    return Str(p, n);
  }

  // Macro-replace a run of text lines and append it to the output, turning each
  // _Pragma("...") into a pragma ([cpp.pragma.op]).
  bool flush(Toks& pending) {
    if (pending.n == 0) return true;
    Toks e;
    steps = 0;
    bool good = expand(span(pending), e);
    pending.n = 0;
    for (u32 i = 0; good && i < e.n; i++) {
      Token t = e[i];
      if (t.isIdent("_Pragma")) {
        if (i + 3 >= e.n || !e[i + 1].isPunct("(") || e[i + 2].kind != Kind::StrLit ||
            !e[i + 3].isPunct(")")) {
          good = fail("line %u: malformed _Pragma", t.line);
          break;
        }
        LexResult lr = lex(d, destringize(e[i + 2].text), arena);
        if (!lr.ok) {
          good = fail("line %u: malformed _Pragma", t.line);
        } else {
          for (u32 k = 0; k < lr.tokens.n; k++) {
            lr.tokens[k].nl = false;
            lr.tokens[k].line = t.line;
          }
          Token hash = t;
          hash.kind = Kind::Punct;
          hash.text = Str("#");
          good = pragma(hash, span(lr.tokens));
        }
        free(lr.tokens.p);
        i += 3;
        if (i + 1 < e.n) {
          e[i + 1].ws = true;
          e[i + 1].nl = true;
          e[i + 1].line = t.line;
        }
        continue;
      }
      // text after a pragma line starts a new line
      if (afterPragma) t.nl = true;
      afterPragma = false;
      out.push(t);
    }
    free(e.p);
    if (!good && files.n) {
      char msg[600];
      snprintf(msg, sizeof msg, "%.*s: %s", files[files.n - 1].shown.n, files[files.n - 1].shown.p, err);
      memcpy(err, msg, sizeof err);
    }
    return good;
  }

  bool directive(const Token& hash, Span ts);
  bool processFile(Str shown, Str path, u32 dirIdx, Str src, Origin origin);
};

// One directive line, after its `#`.
bool PP::directive(const Token& hash, Span ts) {
  if (ts.n == 0) return true;  // [cpp.null]
  const Token& dt = ts[0];
  Span args = sub(ts, 1);
  if (dt.kind != Kind::Ident) return active() ? fail("invalid preprocessing directive") : true;
  Str w = dt.text;

  auto openFrame = [&](bool good, bool c) {
    if (!good) return false;
    frames.push(Frame{true, c, c, false});
    return true;
  };
  auto isDef = [&](bool negate, bool& c) {
    Str n;
    if (!oneIdent(args, n)) return false;
    c = isDefined(n) != negate;
    return true;
  };
  bool isIf = w == Str("if"), isIfdef = w == Str("ifdef"), isIfndef = w == Str("ifndef");
  if (isIf || isIfdef || isIfndef) {
    if (!active()) {
      frames.push(Frame{false, true, false, false});
      return true;
    }
    bool c = false;
    bool good = isIf ? evalCondition(args, c) : isDef(isIfndef, c);
    return openFrame(good, c);
  }
  bool isElif = w == Str("elif"), isElifdef = w == Str("elifdef"), isElifndef = w == Str("elifndef");
  bool isElse = w == Str("else");
  if (isElif || isElifdef || isElifndef || isElse) {
    if (isElse && args.n != 0 && !d.extraTokens && (frames.n == 0 || frames[frames.n - 1].parentActive))
      return fail("extra tokens after #else");
    if (frames.n == 0) return fail("#%.*s without #if", w.n, w.p);
    Frame& f = frames[frames.n - 1];
    if (f.sawElse) return fail("#%.*s after #else", w.n, w.p);
    if (f.parentActive && !f.taken) {
      bool c = true;
      bool good = isElse ? true : isElif ? evalCondition(args, c) : isDef(isElifndef, c);
      if (!good) return false;
      Frame& g = frames[frames.n - 1];
      g.taken = c;
      g.active = c;
      g.sawElse = isElse;
    } else {
      f.active = false;
      f.sawElse = isElse;
    }
    return true;
  }
  if (w == Str("endif")) {
    if (frames.n == 0) return fail("#endif without #if");
    if (args.n != 0 && !d.extraTokens && frames[frames.n - 1].parentActive)
      return fail("extra tokens after #endif");
    frames.n--;
    return true;
  }
  if (!active()) return true;
  if (w == Str("define")) return define(args);
  if (w == Str("undef")) {
    Str n;
    if (!oneIdent(args, n)) return false;
    if (oneOf(n, kReserved) || (!d.keywordMacro && forbiddenMacroName(n, true)))
      return fail("#undef: '%.*s' cannot be a macro name", n.n, n.p);
    macros.erase(n);  // [cpp.scope]/2
    return true;
  }
  if (w == Str("error")) return fail("#error");  // [cpp.error]
  if (w == Str("warning") || w == Str("line")) return true;
  if (w == Str("pragma")) return pragma(hash, args);
  if (w == Str("ident") || w == Str("sccs")) {
    if (!d.identDirective) return fail("invalid preprocessing directive #%.*s", w.n, w.p);
    emitDirective(hash, w, args);
    return true;
  }
  if (w == Str("assert") || w == Str("unassert"))
    return d.assertDirective ? true : fail("invalid preprocessing directive #%.*s", w.n, w.p);
  bool next = w == Str("include_next");
  if (w == Str("include") || next) {
    if (next && !d.includeNext) return fail("invalid preprocessing directive #include_next");
    Str name;
    bool angled = false;
    if (!headerOf(args, name, angled)) return false;
    Found f;
    if (!findHeader(name, angled, next, f)) {
      // a header of the standard library the implementation does not provide yet (component 12)
      if (cfg.libraryStop && angled && !next && oneOf(name, kLibraryHeaders))
        return fail("%.*s:%u: #include <%.*s>: the header <%.*s> of the C++ standard library is not in the reference yet ([headers], [cpp.include]/4)",
                    files[files.n - 1].shown.n, files[files.n - 1].shown.p, hash.line, name.n, name.p, name.n, name.p);
      return fail("#include: file '%.*s' not found", name.n, name.p);
    }
    if (once.find(f.path)) return true;
    if (files.n >= cfg.maxDepth) return fail("#include nested too deeply");
    Str src;
    if (!readFile(f.path, src)) return fail("cannot read '%.*s'", f.path.n, f.path.p);
    return processFile(f.shown, f.path, f.dirIdx, src, f.origin);
  }
  return fail("invalid preprocessing directive #%.*s", w.n, w.p);
}

// Phase 4 of one file. Text lines accumulate so that a macro invocation can span lines
// ([cpp.replace.general]/13); a directive or the end of the file ends the run.
bool PP::processFile(Str shown, Str path, u32 dirIdx, Str src, Origin origin) {
  LexResult lr = lex(d, src, arena);
  if (!lr.ok) {
    free(lr.tokens.p);
    return fail("%.*s: line %u: %s", shown.n, shown.p, lr.errorLine, lr.error);
  }
  for (u32 k = 0; k < lr.tokens.n; k++) lr.tokens[k].origin = origin;
  files.push(FileCtx{shown, path, dirIdx, frames.n, origin});
  Toks pending;
  const Toks& ts = lr.tokens;
  bool good = true;
  for (u32 i = 0; good && i < ts.n;) {
    u32 j = i + 1;
    while (j < ts.n && !ts[j].nl) j++;
    if (ts[i].nl && ts[i].isHash()) {
      good = flush(pending);
      if (good) {
        u32 line = ts[i].line;
        good = directive(ts[i], Span{ts.p + i + 1, j - i - 1});
        if (!good && !strstr(err, ": ")) {
          char msg[600];
          snprintf(msg, sizeof msg, "%.*s:%u: %s", shown.n, shown.p, line, err);
          memcpy(err, msg, sizeof err);
        }
      }
    } else if (active()) {
      for (u32 k = i; k < j; k++) pending.push(ts[k]);
    }
    i = j;
  }
  if (good) good = flush(pending);
  if (good && frames.n != files[files.n - 1].frameDepth)
    good = fail("%.*s: unterminated conditional directive", shown.n, shown.p);
  files.n--;
  free(pending.p);
  free(lr.tokens.p);
  return good;
}

}  // namespace

void forMode(Config& cfg, bool phase7, Str lib) {
  if (!phase7) return;
  cfg.implFrom = cfg.dirs.n;
  cfg.dirs.push(lib);
  cfg.libraryStop = true;
}

Result preprocess(const Config& cfg, const char* predef, const char* path, Arena& arena, Origin origin) {
  Result r;
  PP pp(cfg, arena);
  bool good = true;
  if (predef) {
    Str src;
    good = pp.readFile(Str(predef), src) || pp.fail("cannot read '%s'", predef);
    if (good) good = pp.processFile(Str("<predefined>"), Str("<predefined>"), 0, src, Origin::Main);
    pp.out.n = 0;
    pp.afterPragma = false;
  }
  if (good) {
    Str src, canonical;
    Str p(path);
    good = pp.readFile(p, src) || pp.fail("cannot read '%s'", path);
    if (!pp.resolve(p, canonical)) canonical = p;
    if (good) good = pp.processFile(p, canonical, 0, src, origin);
  }
  r.ok = good;
  if (!good) r.error = arena.copy(pp.err, static_cast<u32>(strlen(pp.err) + 1)).p;
  r.tokens = pp.out;
  return r;
}

}  // namespace pp
