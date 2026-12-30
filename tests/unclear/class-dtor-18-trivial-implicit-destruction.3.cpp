// Probe of docs/UNCLEAR.md (S61). Run: clang++ -std=c++2c -pedantic-errors class-dtor-18-trivial-implicit-destruction.3.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-dtor-18-trivial-implicit-destruction.3.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected, error: static assertion expression is not an integral constant expression
// g++: rejected, error: non-constant condition for static assertion
// kijun: ill-formed: line 5: the condition of the static_assert-declaration is not a constant expression: an operation it evaluates would have undefined or erroneous behavior ([expr.const.core]/2): an object w
// [expr.prim.id.dtor]/3's `C().C::~C()` ("undefined behavior: temporary of type C destroyed twice", `struct C { };`) in a
// constant expression.
struct C { };
constexpr int f() { C().C::~C(); return 0; }
static_assert(f() == 0);
int main() { return f(); }
