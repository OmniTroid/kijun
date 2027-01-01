// Probe of docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3 entry (S84): the extra bits of a created W's 40-bit x (byte 4, 9), read as
// the e of a Q created over the W. Same commands. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 16 everywhere, no
// sanitizer report. kijun: exit 16.
#include <new>
struct W { int x : 40; char z[3]; };
struct Q { int a; unsigned char e; char f[3]; };
int main() {
  alignas(W) unsigned char buf[8] = {1, 0, 0, 0, 9, 1, 2, 3};
  W* q = static_cast<W*>(operator new(sizeof(W), &buf));
  int x = q->x;
  Q* r = static_cast<Q*>(operator new(sizeof(Q), q));
  return r->e + 7 + x - 1;
}
