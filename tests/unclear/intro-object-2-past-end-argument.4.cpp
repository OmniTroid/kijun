// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors intro-object-2-past-end-argument.4.cpp -fsyntax-only (and g++)
// The non-allocating form at a past-the-end pointer in a constant expression: [intro.object]/16 creates nothing during constant
// evaluation, so the write through the result is a write past the end of `p.a`.
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0, 2026-12-31: clang++ rejected ("static assertion expression is not an
// integral constant expression"); g++ rejected ("non-constant condition for static assertion"). kijun: ill-formed ([expr.const.core]/2,
// the conversion from void*).
#include <new>
struct P { int a; int b; };
constexpr int f() {
  P p{1, 2};
  int* q = static_cast<int*>(operator new(sizeof(int), &p.a + 1));
  *q = 5;
  return p.b;
}
static_assert(f() == 5);
int main() {}
