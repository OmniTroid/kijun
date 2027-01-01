// Probe of docs/UNCLEAR.md's [expr.static.cast]/12 entry (S84), in constant evaluation: the same with *p read. Run: clang++ / g++
// -std=c++2c -pedantic-errors -fsyntax-only. Observed 2027-01-01: clang 21.1.8 rejects, "static assertion expression is not an
// integral constant expression" (note: "cast from 'void *' is not allowed in a constant expression because the pointed object type
// 'U' is not similar to the target type 'char'", [expr.const.core]/2); GCC 16.2.0 rejects, "non-constant condition for static
// assertion" ("accessing 'U::c' member instead of active 'U::i' member in constant expression": the pointer to c, reading (b)).
// kijun: ill-formed by [expr.const.core]/2's conversion from void*, as Clang.
union U { char c; int i; };
constexpr int f() {
  U u;
  u.i = 3;
  void* v = &u;
  char* p = static_cast<char*>(v);
  return *p;
}
static_assert(f() == 3);
int main() { return 0; }
