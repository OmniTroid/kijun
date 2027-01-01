// Probe of docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3, [intro.object]/13 entry (S84): an S created over a static Q of the same
// layout, then an unsigned char over its padding byte 1. Run: clang++ / g++ -std=c++2c -pedantic-errors, -O0 and -O2, and
// -fsanitize=address,undefined through asan-run. Observed 2027-01-01, clang 21.1.8 and GCC 16.2.0: exit 7 everywhere (the byte 0),
// no sanitizer report. kijun (S84): exit 7 (tests/run/operator-new-non-allocating-class-padding-over-padding.cpp).
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
Q w{1, 2};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&w) Q{1, 2};
  return r;
}
