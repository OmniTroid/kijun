// expect: exit 0
// Itanium C++ ABI 2.4 (policy, MODEL.md 14 [I]): a class with a virtual base class is dynamic, with a
// virtual table pointer at offset 0 unless it has a primary base; the non-virtual part (nvsize, nvalign)
// then the virtual base class subobjects in inheritance graph order, an empty one at offset 0 unless that
// conflicts, a nearly empty one the primary base sharing the pointer; [expr.sizeof]/2 the size of a most
// derived object. Probed against Clang and GCC: a diamond, a virtual and a non-virtual V, empty and
// nearly empty virtual bases, tail padding before the virtual bases, an indirect primary base.
struct V { int v; };
struct A : virtual V { int a; };
struct B : virtual V { int b; };
struct D : A, B { int d; };
struct Z : V { int z; };
struct AA : A, Z { int aa; };
struct E { };
struct AE : virtual E { int a; };
struct BE : virtual E { int b; };
struct DE : AE, BE { };
struct N : virtual E { };
struct C : virtual N { int c; };
struct C2 : virtual N, virtual V { int c; };
struct T : virtual V { char c; };
struct T2 : T { char t; };
struct W : virtual A, virtual B { };
struct X1 : virtual N { };
struct X2 : virtual N { };
struct XX : X1, X2 { };
struct Q : virtual V, virtual N { };
int main() {
  D d;
  if (sizeof(D) != 40 || sizeof(A) != 16 || sizeof(B) != 16) return 1;
  if ((void*)static_cast<V*>(&d) != (void*)(&d.d + 1) || (void*)static_cast<A*>(&d) != (void*)&d) return 2;
  if ((void*)static_cast<B*>(&d) == (void*)&d || (void*)(&d.b + 1) != (void*)&d.d) return 3;
  A a;
  if ((void*)&a.v != (void*)(&a.a + 1)) return 4;
  AA aa;
  if (sizeof(AA) != 32 || (void*)static_cast<Z*>(&aa) != (void*)(&aa.a + 1)) return 5;
  if ((void*)&aa.aa != (void*)(&aa.z + 1) || (void*)static_cast<V*>(static_cast<A*>(&aa)) != (void*)(&aa.aa + 1)) return 6;
  if ((void*)static_cast<V*>(static_cast<Z*>(&aa)) != (void*)static_cast<Z*>(&aa)) return 7;
  AE ae;
  if (sizeof(AE) != 16 || (void*)static_cast<E*>(&ae) != (void*)&ae) return 8;
  DE de;
  if (sizeof(DE) != 32 || (void*)static_cast<E*>(&de) != (void*)&de || (void*)static_cast<BE*>(&de) == (void*)&de) return 9;
  N n;
  if (sizeof(N) != 8 || (void*)static_cast<E*>(&n) != (void*)&n) return 10;
  C c;
  if (sizeof(C) != 16 || (void*)static_cast<N*>(&c) != (void*)&c || (void*)static_cast<E*>(&c) != (void*)&c) return 11;
  C2 c2;
  if (sizeof(C2) != 16 || (void*)static_cast<N*>(&c2) != (void*)&c2 || (void*)&c2.v != (void*)(&c2.c + 1)) return 12;
  T t;
  if (sizeof(T) != 16 || (void*)&t.v == (void*)(&t.c + 1)) return 13;
  T2 t2;
  if (sizeof(T2) != 16 || (void*)&t2.t != (void*)(&t2.c + 1) || (void*)&t2.v == (void*)(&t2.t + 1)) return 14;
  W w;
  if (sizeof(W) != 40 || (void*)&w.v != (void*)(&w.a + 1) || (void*)static_cast<B*>(&w) != (void*)(&w.v + 1)) return 15;
  XX xx;
  if (sizeof(XX) != 16 || (void*)static_cast<N*>(&xx) != (void*)&xx || (void*)static_cast<X2*>(&xx) == (void*)&xx) return 16;
  Q q;
  if (sizeof(Q) != 16 || (void*)static_cast<N*>(&q) != (void*)&q || (void*)static_cast<V*>(&q) == (void*)&q) return 17;
  return 0;
}
