// expect: undefined: the operand of a dynamic_cast refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/6
// [class.cdtor]/6 (MODEL.md 14 [I]): in R's constructor, an A* to L's A; its static type A is a base of R,
// but the object is not R's: the draft considers R a most derived object, which does not contain it.
// Clang and GCC give L's subobject, whose record of the dynamic type holds L.
struct A { virtual ~A() {} };
struct L : A { };
struct R : A { R(A* other); };
struct D : L, R { D() : R(static_cast<L*>(this)) {} };
R::R(A* other) { dynamic_cast<void*>(other); }
int main() { D d; return 0; }
