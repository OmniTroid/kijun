// expect: exit 0
// MODEL.md 9.1 [I]: in the mem-initializer of B, constructed as a base class subobject of D, for B's base
// class C, a virtual call through a V* to the shared virtual base class subobject V, constructed by D
// before B: V is a base of B, so [class.cdtor]/4 does not make it undefined, and [class.base.init]/18
// concerns calls for the object under construction (its example's `f()` is `(*this).f()`), here a
// subobject already constructed. The draft does not say which final overrider runs (candidate Core
// issue): the reference runs the one of the class recorded in V, A's, constructed last, as GCC does;
// Clang runs D's. A and D return the same letter here, so the output does not depend on it.
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } virtual ~V() {} };
struct A : virtual V { char f() override { return 'x'; } };
struct C { C(char c) { putchar(c); } };
struct B : virtual V, C { B(V* v) : C(v->f()) { putchar(v->f()); } char f() override { return 'b'; } };
struct D : A, B { D() : B(static_cast<A*>(this)) {} char f() override { return 'x'; } };
int main() { D d; putchar('\n'); return 0; }
