// expect: exit 0
// [intro.object]/13, /16, [obj.lifetime]/5, [class.bit]/1 (S82; MODEL.md 9.4's S81 [I], reading (a)): a W created over two ints
// gets its bit-field wider than its type the value of its value bits, the first int's 5, and its array the bytes of the second
// int after the extra byte, 1, 2 and 3 little-endian
#include <new>
struct W { int x : 40; char z[3]; };
int a[2] = {5, 0x030201FF};
int main() {
  W* w = static_cast<W*>(operator new(sizeof(W), a));
  if (w->x != 5) return 1;
  if (w->z[0] != 1 || w->z[1] != 2 || w->z[2] != 3) return 2;
  return 0;
}
