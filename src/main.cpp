#include <limits.h>
#include <pthread.h>
#include <unistd.h>

#include "lang/lang.h"
#include "lang/entities.h"
#include "lang/lookup.h"
#include "lex/token.h"
#include "pp/pp.h"

static const char* kindName(pp::Kind k) {
  switch (k) {
    case pp::Kind::Ident: return "ident";
    case pp::Kind::Number: return "number";
    case pp::Kind::CharLit: return "char";
    case pp::Kind::StrLit: return "string";
    case pp::Kind::HeaderName: return "header";
    case pp::Kind::Punct: return "punct";
    case pp::Kind::Other: return "other";
    case pp::Kind::Placemarker: return "placemarker";
  }
  return "?";
}

static bool readFile(const char* path, Str& out) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  char* buf = static_cast<char*>(malloc(n > 0 ? static_cast<size_t>(n) : 1));
  if (!buf || fread(buf, 1, static_cast<size_t>(n), f) != static_cast<size_t>(n)) {
    fclose(f);
    return false;
  }
  fclose(f);
  out = Str(buf, static_cast<u32>(n));
  return true;
}

static bool dialectByName(const char* n, Dialect& d) {
  if (strcmp(n, "standard") == 0) d = Dialect::standard();
  else if (strcmp(n, "clang") == 0) d = Dialect::clang();
  else if (strcmp(n, "gcc") == 0) d = Dialect::gcc();
  else if (strcmp(n, "msvc") == 0) d = Dialect::msvc();
  else return false;
  return true;
}

// Lines `absent NAME` and `KEY VALUE`.
static bool readAnswers(const char* path, pp::Config& cfg, Arena& arena) {
  Str text;
  if (!readFile(path, text)) return false;
  for (u32 i = 0; i < text.n;) {
    u32 e = i;
    while (e < text.n && text[e] != '\n') e++;
    u32 sp = i;
    while (sp < e && text[sp] != ' ') sp++;
    if (sp < e) {
      Str k = arena.copy(text.p + i, sp - i);
      Str v = arena.copy(text.p + sp + 1, e - sp - 1);
      if (k == Str("absent")) cfg.absent.put(v, true);
      else cfg.answers.put(k, v);
    }
    i = e + 1;
  }
  return true;
}

// The directory of the implementation's headers (component 12) by default: lib/include of the
// repository, found from the executable's location (build/kijun), as kijunref finds it from its own.
static const char* defaultLib(const char* argv0, Arena& arena) {
  static char buf[PATH_MAX], real[PATH_MAX];
  bool found = false;
  if (strchr(argv0, '/')) found = realpath(argv0, real) != nullptr;
  if (!found) {
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    if (n > 0) {
      buf[n] = 0;
      found = realpath(buf, real) != nullptr;
    }
  }
  if (!found) return "lib/include";
  // up from build/kijun to the repository
  for (int k = 0; k < 2; k++) {
    char* slash = strrchr(real, '/');
    if (!slash) return "lib/include";
    *slash = 0;
  }
  Str dir(real);
  char* p = arena.alloc(dir.n + 13);
  memcpy(p, dir.p, dir.n);
  memcpy(p + dir.n, "/lib/include", 13);
  return p;
}

static void print(const Vec<pp::Token>& ts, bool full) {
  for (u32 i = 0; i < ts.n; i++) {
    const pp::Token& t = ts[i];
    if (full) printf("%s %d %d %u ", kindName(t.kind), t.ws, t.nl, t.line);
    fwrite(t.text.p, 1, t.text.n, stdout);
    putchar('\n');
  }
}

struct RunJob {
  const Target* target;
  const Dialect* dialect;
  const Policy* policy;
  const Vec<lex::Token>* tokens;
  const Vec<lex::Token>* lib;   // the library's unit of <typeinfo> (component 12)
  bool events;       // print the event log instead of running the program
  bool checkReuse;   // check each reuse of a classification (lookup.h)
  int status;
};

static void* runJob(void* p) {
  RunJob* job = static_cast<RunJob*>(p);
  lang::Types types;
  lang::Ast ast;
  lang::Program prog;
  lang::Diag diag;
  lang::lookup::ReuseCheck check;
  check.on = job->checkReuse;
  lang::LookupOptions opts;
  opts.check = &check;
  opts.events = job->events ? stdout : nullptr;
  bool ok = lang::translate(*job->target, *job->dialect, *job->policy, *job->tokens, types, ast, prog, diag, &opts, job->lib);
  // --check-reuse: how often a remembered classification was asked for again, and whether each
  // one that was still valid gave the same answer
  if (check.on)
    fprintf(stderr, "reuse: asked %u, reused %u, invalidated %u, mismatches %u\n", check.asked, check.reused,
            check.invalidated, check.mismatches);
  if (check.mismatches > 0) {
    job->status = 3;
    return nullptr;
  }
  if (!ok) {
    // a construct the subset does not model is not an ill-formed program
    bool notYet = lang::isNotYet(diag.msg);
    fprintf(stderr, "%s: %s\n", notYet ? "not in the reference yet" : "ill-formed", diag.msg);
    job->status = notYet ? 4 : 1;
    return nullptr;
  }
  if (job->events) {
    // then the table of functions (entities.h), one function a line, and the table of variables
    lang::lookup::printFuns(stdout, prog.functions, lang::lookup::PrintCx{&types});
    lang::lookup::print(stdout, prog.vars, lang::lookup::PrintCx{&types});
    job->status = 0;
    return nullptr;
  }
  job->status = lang::run(*job->target, prog, types, stdout, stderr);
  return nullptr;
}

// `floats FILE`: one operation of the floating-point kernel per line, as kijunref's `floats`
// mode, for tests/floats.
static bool floatBasic(const char* s, lang::Basic& b) {
  if (strcmp(s, "f32") == 0) b = lang::Basic::Float;
  else if (strcmp(s, "f64") == 0) b = lang::Basic::Double;
  else return false;
  return true;
}
static bool intBasic(const char* s, lang::Basic& b) {
  static const char* const names[] = {"bool", "char", "schar", "uchar", "short", "ushort", "int",
                                      "uint", "long", "ulong", "llong", "ullong"};
  static const lang::Basic bs[] = {lang::Basic::Bool, lang::Basic::Char, lang::Basic::SChar,
                                   lang::Basic::UChar, lang::Basic::Short, lang::Basic::UShort,
                                   lang::Basic::Int, lang::Basic::UInt, lang::Basic::Long,
                                   lang::Basic::ULong, lang::Basic::LLong, lang::Basic::ULLong};
  for (u32 i = 0; i < 12; i++)
    if (strcmp(s, names[i]) == 0) { b = bs[i]; return true; }
  return false;
}
static bool hexVal(const char* s, u64& v) {
  v = 0;
  if (!*s) return false;
  for (; *s; s++) {
    char c = *s;
    u64 d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 16;
    if (d == 16) return false;
    v = v * 16 + d;
  }
  return true;
}
static void floatLine(const Target& t, char* line, FILE* out) {
  using namespace lang;
  char* w[5];
  u32 n = 0;
  for (char* p = strtok(line, " \t\r\n"); p && n < 5; p = strtok(nullptr, " \t\r\n")) w[n++] = p;
  Basic b, other;
  u64 x, y, r;
  Undefined u;
  if (n < 3 || !floatBasic(w[1], b)) { fprintf(out, "bad\n"); return; }
  FloatFormat f = formatOf(t, b);
  int width = static_cast<int>(f.width() / 4);
  static const char* const arith[] = {"add", "sub", "mul", "div"};
  static const char* const cmps[] = {"lt", "gt", "le", "ge", "eq", "ne"};
  for (u32 i = 0; i < 4; i++)
    if (strcmp(w[0], arith[i]) == 0) {
      if (n != 4 || !hexVal(w[2], x) || !hexVal(w[3], y)) break;
      if (!arithFloat(f, static_cast<FloatOp>(i), x, y, r, u)) { fprintf(out, "ub\n"); return; }
      u64 ops[2] = {x, y};
      fprintf(out, "%0*llx %d\n", width, static_cast<unsigned long long>(r), floatConstantOk(f, ops, 2, r) ? 1 : 0);
      return;
    }
  for (u32 i = 0; i < 6; i++)
    if (strcmp(w[0], cmps[i]) == 0) {
      if (n != 4 || !hexVal(w[2], x) || !hexVal(w[3], y)) break;
      fprintf(out, "%d\n", cmpFloat(f, static_cast<CmpOp>(i), x, y) ? 1 : 0);
      return;
    }
  if (strcmp(w[0], "neg") == 0 && n == 3 && hexVal(w[2], x)) {
    fprintf(out, "%0*llx\n", width, static_cast<unsigned long long>(negFloat(f, x)));
    return;
  }
  if (strcmp(w[0], "conv") == 0 && n == 4 && hexVal(w[2], x) && floatBasic(w[3], other)) {
    if (!convFloat(t, other, b, x, r, u)) fprintf(out, "ub\n");
    else fprintf(out, "%0*llx\n", static_cast<int>(formatOf(t, other).width() / 4), static_cast<unsigned long long>(r));
    return;
  }
  if (strcmp(w[0], "toint") == 0 && n == 4 && hexVal(w[2], x) && intBasic(w[3], other)) {
    if (!convFloat(t, other, b, x, r, u)) fprintf(out, "ub\n");
    else if (isSignedBasic(t, other)) fprintf(out, "%lld\n", static_cast<long long>(r));
    else fprintf(out, "%llu\n", static_cast<unsigned long long>(r));
    return;
  }
  if (strcmp(w[0], "fromint") == 0 && n == 4 && intBasic(w[3], other)) {
    const char* d = w[2];
    bool negative = *d == '-';
    if (negative) d++;
    u64 v = 0;
    for (; *d >= '0' && *d <= '9'; d++) v = v * 10 + static_cast<u64>(*d - '0');
    if (negative) v = 0 - v;
    if (!convFloat(t, b, other, convertBits(t, other, v), r, u)) fprintf(out, "ub\n");
    else fprintf(out, "%0*llx\n", width, static_cast<unsigned long long>(r));
    return;
  }
  fprintf(out, "bad\n");
}
static int floatsMode(const char* path) {
  Str src;
  if (!readFile(path, src)) {
    fprintf(stderr, "error: cannot read '%s'\n", path);
    return 1;
  }
  Target t;
  char* buf = static_cast<char*>(malloc(src.n + 1));
  memcpy(buf, src.p, src.n);
  buf[src.n] = 0;
  for (char* line = buf; *line;) {
    char* end = strchr(line, '\n');
    if (end) *end = 0;
    if (*line) floatLine(t, line, stdout);
    if (!end) break;
    line = end + 1;
  }
  return 0;
}

int main(int argc, char** argv) {
  if (argc == 3 && strcmp(argv[1], "floats") == 0) return floatsMode(argv[2]);
  pp::Config cfg;
  Arena arena;
  const char* mode = argc > 1 ? argv[1] : "";
  const char* path = nullptr;
  const char* predef = nullptr;
  const char* lib = nullptr;
  Policy policy;
  bool lexMode = strcmp(mode, "lex") == 0 || strcmp(mode, "lex-full") == 0;
  bool eventsMode = strcmp(mode, "events") == 0;
  bool runMode = strcmp(mode, "run") == 0 || eventsMode;
  bool checkReuse = false;
  bool tokMode = strcmp(mode, "tokens") == 0 || runMode;
  bool ppMode = strcmp(mode, "pp-tokens") == 0 || strcmp(mode, "pp-full") == 0 || tokMode;
  bool bad = !lexMode && !ppMode;
  for (int i = 2; i < argc && !bad; i++) {
    const char* a = argv[i];
    bool more = i + 1 < argc;
    if (strcmp(a, "--dialect") == 0 && more) bad = !dialectByName(argv[++i], cfg.dialect);
    else if (strcmp(a, "-I") == 0 && more) cfg.dirs.push(Str(argv[++i]));
    else if (strcmp(a, "--predef") == 0 && more) predef = argv[++i];
    // the directory of the implementation's headers (component 12)
    else if (strcmp(a, "--lib-include") == 0 && more) lib = argv[++i];
    // the order of the evaluations the draft leaves open (formal/Cxx/Policy.lean)
    else if (strcmp(a, "--order") == 0 && more) {
      const char* o = argv[++i];
      if (strcmp(o, "ltr") == 0) policy.order = Order::LeftToRight;
      else if (strcmp(o, "rtl") == 0) policy.order = Order::RightToLeft;
      else bad = true;
    }
    // how often an implicit assignment assigns a virtual base class subobject (formal/Cxx/Policy.lean)
    else if (strcmp(a, "--vbase-assign") == 0 && more) {
      const char* o = argv[++i];
      if (strcmp(o, "each") == 0) policy.vbaseAssign = VBaseAssign::EachBase;
      else if (strcmp(o, "once") == 0) policy.vbaseAssign = VBaseAssign::Once;
      else bad = true;
    }
    // when a parameter is destroyed ([expr.call]/7; formal/Cxx/Policy.lean)
    else if (strcmp(a, "--param-end") == 0 && more) {
      const char* o = argv[++i];
      if (strcmp(o, "itanium") == 0) policy.paramEnd = ParamEnd::Itanium;
      else if (strcmp(o, "exit") == 0) policy.paramEnd = ParamEnd::AtExit;
      else bad = true;
    }
    // the limits of constant evaluation ([implimits]; formal/Cxx/Policy.lean, S52)
    else if ((strcmp(a, "--constexpr-depth") == 0 || strcmp(a, "--constexpr-steps") == 0) && more) {
      const char* o = argv[++i];
      char* end = nullptr;
      unsigned long long n = strtoull(o, &end, 10);
      if (!*o || *end || n > 0xffffffffull) bad = true;
      else if (a[12] == 'd') policy.constexprDepth = static_cast<u32>(n);
      else policy.constexprSteps = static_cast<u32>(n);
    }
    // how far the stack is unwound before std::terminate (formal/Cxx/Policy.lean)
    else if (strcmp(a, "--terminate-unwind") == 0 && more) {
      const char* o = argv[++i];
      if (strcmp(o, "itanium") == 0) policy.terminateUnwind = TerminateUnwind::Itanium;
      else if (strcmp(o, "full") == 0) policy.terminateUnwind = TerminateUnwind::Full;
      else bad = true;
    }
    else if (strcmp(a, "--answers") == 0 && more) bad = !readAnswers(argv[++i], cfg, arena);
    else if (strcmp(a, "--check-reuse") == 0 && runMode) checkReuse = true;
    else if (a[0] != '-' && !path) path = a;
    else bad = true;
  }
  if (bad || !path) {
    fprintf(stderr,
            "usage: kijun (lex | lex-full | pp-tokens | pp-full | tokens | run | events | floats) [--dialect standard|clang|gcc|msvc]\n"
            "           [--order ltr|rtl] (run: the order of evaluations the draft leaves open)\n"
            "           [--vbase-assign each|once] (run: how often an implicit assignment assigns a virtual base)\n"
            "           [--terminate-unwind itanium|full] (run: how far the stack is unwound before std::terminate)\n"
            "           [--param-end itanium|exit] (run: when a parameter is destroyed)\n"
            "           [--constexpr-depth N] [--constexpr-steps N] (run, events: the limits of constant evaluation)\n"
            "           (events: the event log of phase 7, one event a line, then the functions)\n"
            "           [--lib-include dir] (run, events: the implementation's headers; by default lib/include beside build/)\n"
            "           [--check-reuse] (run, events: check each reuse of a name's classification)\n"
            "           [-I dir]... [--predef file] [--answers file] FILE\n");
    return 2;
  }
  bool full = strcmp(mode, "lex-full") == 0 || strcmp(mode, "pp-full") == 0;
  if (lexMode) {
    Str src;
    if (!readFile(path, src)) {
      fprintf(stderr, "error: cannot read '%s'\n", path);
      return 1;
    }
    pp::LexResult r = pp::lex(cfg.dialect, src, arena);
    if (!r.ok) {
      fprintf(stderr, "error: line %u: %s\n", r.errorLine, r.error);
      return 1;
    }
    print(r.tokens, full);
    return 0;
  }
  // the phase-7 modes search the implementation's headers last (pp::forMode)
  if (!lib) lib = defaultLib(argv[0], arena);
  pp::forMode(cfg, runMode, Str(lib));
  pp::Result r = pp::preprocess(cfg, predef, path, arena);
  if (!r.ok) {
    // a header of the standard library the implementation does not provide yet
    if (runMode && lang::isNotYet(r.error)) {
      fprintf(stderr, "not in the reference yet: %s\n", r.error);
      return 4;
    }
    fprintf(stderr, "error: %s\n", r.error);
    return 1;
  }
  if (tokMode) {
    // phases 5 and 6
    Target target;
    lex::Tokens ts;
    lex::convert(target, cfg.dialect, r.tokens, arena, ts);
    if (!ts.ok) {
      // as kijunref: in run mode a token that does not convert makes the program ill-formed
      bool notYet = runMode && lang::isNotYet(ts.error);
      fprintf(stderr, "%s: %s\n", notYet ? "not in the reference yet" : runMode ? "ill-formed" : "error", ts.error);
      return notYet ? 4 : 1;
    }
    if (runMode) {
      // the library's unit of <typeinfo> (component 12), preprocessed on its own, with the implementation's
      // headers only: added to a translation unit whose dynamic_cast to a reference type needs
      // std::bad_cast and which has not included it (translateWithLog in Translate.lean)
      static lex::Tokens libTs;
      {
        pp::Config lcfg;
        lcfg.dialect = cfg.dialect;
        lcfg.answers = cfg.answers;
        lcfg.absent = cfg.absent;
        pp::forMode(lcfg, true, Str(lib));
        Str dir(lib);
        char* lpath = arena.alloc(dir.n + 10);
        memcpy(lpath, dir.p, dir.n);
        memcpy(lpath + dir.n, "/typeinfo", 10);
        pp::Result lr = pp::preprocess(lcfg, predef, lpath, arena, pp::Origin::Impl);
        if (lr.ok) lex::convert(target, cfg.dialect, lr.tokens, arena, libTs);
        if (!lr.ok || !libTs.ok) libTs.tokens.n = 0;
      }
      // phase 7 and execution in the abstract machine
      static RunJob job;
      job.target = &target;
      job.dialect = &cfg.dialect;
      job.policy = &policy;
      job.tokens = &ts.tokens;
      job.lib = &libTs.tokens;
      job.events = eventsMode;
      job.checkReuse = checkReuse;
      // deep recursion is bounded by the machine's own limits, not the host stack
      pthread_attr_t attr;
      pthread_attr_init(&attr);
      pthread_attr_setstacksize(&attr, static_cast<size_t>(2) << 30);
      pthread_t th;
      if (pthread_create(&th, &attr, runJob, &job) != 0) return 3;
      pthread_join(th, nullptr);
      return job.status;
    }
    for (u32 i = 0; i < ts.tokens.n; i++) lex::describe(target, ts.tokens[i], stdout);
    return 0;
  }
  print(r.tokens, full);
  return 0;
}
