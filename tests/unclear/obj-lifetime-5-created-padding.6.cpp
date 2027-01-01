// Probe of docs/UNCLEAR.md's [obj.lifetime]/5 entry (S84): over a Q new Q() value-initialized. Same commands. Observed 2027-01-01:
// clang 21.1.8 and GCC 16.2.0 exit 7 everywhere, no sanitizer report. kijun: exit 7.
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q* w = new Q();
  S* q = static_cast<S*>(operator new(sizeof(S), w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (w) Q{1, 2};
  delete w;
  return r;
}
