// expect: not in the reference yet: a read of an object of class type with a subobject that implicit object creation by a call of a non-allocating form created over the extra bits of a bit-field wider than its type after a store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them), with no value written since, is not in the reference yet
// [class.bit]/1, [class.copy.assign]/12 (S84; MODEL.md 9.1's S82 [I]): a copy of a W stores its 40-bit x, after which the extra bits
// have no value the draft gives; a copy of the P created over them reads its e: a stop naming the case
#include <new>
struct W { int x : 40; char z[3]; };
struct P { int a; unsigned char e; char f[3]; };
W s;
int main() {
  W t{5, {1, 2, 3}};
  s = t;
  P* p = static_cast<P*>(operator new(sizeof(P), &s));
  P c = *p;
  int r = c.a == 5 ? 0 : 1;
  new (&s) W{};
  return r;
}
