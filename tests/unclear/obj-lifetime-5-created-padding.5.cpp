// Probe of docs/UNCLEAR.md's [obj.lifetime]/5 entry (S84): over a Q new Q default-initialized. Same commands. Observed 2027-01-01:
// clang 21.1.8 exit 7 at -O0, 8 at -O2; GCC 16.2.0 exit 7; no sanitizer report. kijun: undefined (the padding indeterminate, its
// comparison [basic.indet]/2; tests/run/ub-operator-new-non-allocating-class-padding-over-new-indeterminate.cpp).
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q* w = new Q;
  w->a = 1; w->b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  int r = c == 0 ? 7 : 8;
  new (w) Q{1, 2};
  delete w;
  return r;
}
