// expect: exit 16
// [obj.lifetime]/5, [class.bit]/1 (S84; S82's extra bits, padding bits): a W created over bytes has the extra bits of its 40-bit x (byte
// 4, 9) from the storage; a Q created over the W reads them as its e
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
