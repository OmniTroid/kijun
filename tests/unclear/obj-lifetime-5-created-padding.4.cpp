// Probe of docs/UNCLEAR.md's [obj.lifetime]/5 entry (S84): over an automatic default-initialized Q. Same commands. Observed 2027-01-01:
// clang 21.1.8 exit 8 at -O0 and -O2, GCC 16.2.0 exit 7 (the stack's byte), no sanitizer report. kijun: erroneous behavior
// (tests/run/eb-operator-new-non-allocating-class-padding-over-automatic-padding.cpp).
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q w;
  w.a = 1; w.b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  int r = c == 0 ? 7 : 8;
  new (&w) Q{1, 2};
  return r;
}
