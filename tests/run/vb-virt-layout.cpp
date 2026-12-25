// expect: exit 0
// Itanium C++ ABI 2.4 (policy, MODEL.md 14 [I]) with polymorphic virtual base classes: a nearly empty
// polymorphic virtual base class is the primary base of a class without a dynamic non-virtual base,
// sharing its pointer at offset 0 (A, F, H); in a most derived object it is at the address of the first
// subobject whose primary base it is (an indirect primary base, D's V at A's, G's V at F's); one that is
// not nearly empty keeps a pointer of its own after the non-virtual part (E's W, G's W); a polymorphic
// class whose only dynamic part is a virtual base class (A); one polymorphic only by a virtual
// destructor (N). [expr.sizeof]/2 the size of a most derived object. Probed against Clang and GCC.
struct V { virtual void f() { } };
struct A : virtual V { };
struct B : virtual V { int b; };
struct D : A, B { };
struct W { virtual void g() { } long w; };
struct E : virtual W { int e; };
struct F : virtual W, virtual V { };
struct G : E, F { char g; };
struct H : virtual V { virtual void h() { } };
struct I : H, virtual W { };
struct N { virtual ~N() { } };
struct M : virtual N { int m; };
struct P : M, virtual V { };
int main() {
  if (sizeof(V) != 8 || sizeof(A) != 8 || sizeof(B) != 16 || sizeof(D) != 24) return 1;
  if (sizeof(W) != 16 || sizeof(E) != 32 || sizeof(F) != 24 || sizeof(G) != 48) return 2;
  if (sizeof(H) != 8 || sizeof(I) != 24 || sizeof(M) != 16 || sizeof(P) != 24) return 3;
  D d;
  if ((void*)(V*)&d != (void*)&d || (void*)(A*)&d != (void*)&d || (void*)(B*)&d == (void*)&d) return 4;
  if ((void*)(V*)(B*)&d != (void*)&d) return 5;
  G g;
  if ((void*)(W*)&g == (void*)(&g.e + 1) || (void*)(E*)&g != (void*)&g) return 6;
  if ((void*)(F*)&g != (void*)(V*)&g || (void*)(F*)&g == (void*)&g || (void*)(W*)&g == (void*)(F*)&g) return 7;
  I i;
  if ((void*)(V*)&i != (void*)&i || (void*)(H*)&i != (void*)&i || (void*)(W*)&i == (void*)&i) return 8;
  P p;
  if ((void*)(N*)&p != (void*)&p || (void*)(M*)&p != (void*)&p) return 9;
  if ((void*)(V*)&p == (void*)&p || (void*)(V*)&p == (void*)(&p.m + 1)) return 10;
  return 0;
}
