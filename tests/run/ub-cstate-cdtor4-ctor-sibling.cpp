// expect: undefined: a virtual function called through an object expression that refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/4
// [class.cdtor]/4 without virtual base classes: D's base class subobject A is constructed before B
// ([class.base.init]/15), and B's constructor calls a virtual function through a pointer to its sibling A,
// a base class subobject of the complete object that is neither B nor a base of B. A's record of the
// dynamic type holds A; the construction states say B is under construction (MODEL.md 9.1). Clang runs
// D's final overrider, GCC A's.
extern "C" int putchar(int);
struct A { virtual void f() { putchar('a'); } };
struct B { B(A* a) { a->f(); } virtual void g() {} };
struct D : A, B { D() : B(this) {} void f() override { putchar('d'); } };
int main() { D d; putchar('\n'); return 0; }
