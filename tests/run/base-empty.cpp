// expect: exit 63
// [intro.object]/10: [I] an empty base class subobject has zero size, unless another subobject
// of its class would share its address; [expr.sizeof]/2
struct E { int f() const { return 4; } };
struct A : E { char c; };
struct B : A { };
struct C : E { E e; };            // e cannot share the address of the E base
struct D : E { char c; E e; };    // e after c: no conflict
struct H { E e1; };
struct K : E { H h; };            // h's E at the address of the base E: h moves
struct L : E { int : 0; char c; };
struct N { int : 3; };            // not empty: an unnamed bit-field of nonzero width
struct P : N { char c; };
int main() {
  int r = 0;
  if (sizeof(A) == 1 && sizeof(B) == 1 && sizeof(C) == 2 && sizeof(D) == 2) r += 1;
  if (sizeof(K) == 2 && sizeof(L) == 1 && sizeof(N) == 1 && sizeof(P) == 2) r += 2;
  A a;
  if ((void*)&a == (void*)&a.c && a.f() == 4) r += 4;
  C c;
  if ((void*)&c.e != (void*)&c) r += 8;
  D d;
  if ((void*)&d.e == (void*)(&d.c + 1)) r += 16;
  K k;
  if ((void*)&k.h != (void*)&k) r += 32;
  return r;
}
