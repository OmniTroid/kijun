// expect: undefined: a virtual function called through an object expression that refers to a base class subobject of the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/4
// [class.cdtor]/4 during destruction: D's base class subobject B is destroyed before A
// ([class.dtor]/13); B's destructor calls a virtual function through a pointer to its sibling A, a base
// class subobject of the complete object that is neither B nor a base of B. Clang and GCC run A's final
// overrider in D's virtual table for A, D's destructor having started.
extern "C" int putchar(int);
struct A { virtual void f() { putchar('a'); } virtual ~A() {} };
struct B { A* sib = nullptr; virtual void g() {} virtual ~B() { if (sib) sib->f(); } };
struct D : A, B { void f() override { putchar('d'); } D() { sib = this; } };
int main() { { D d; } putchar('\n'); return 0; }
