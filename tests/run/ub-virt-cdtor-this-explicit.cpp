// expect: undefined: a virtual function called through an object expression that refers to the complete object of the object under construction or destruction, not to it or a base class subobject of it [class.cdtor]/4
// [class.cdtor]/4: `(*this).f()` in D's g, called from B's destructor, is a virtual call through an
// explicit class member access whose object expression refers to the complete object of the B under
// destruction, not to it or a base class subobject of it: undefined. (`f()` alone is not an explicit
// class member access: virt-cdtor-this-shared-record.cpp.) Clang's and GCC's binaries run B::f.
extern "C" int putchar(int);
struct D;
struct B { virtual void f() { putchar('b'); } ~B(); };
struct D : B { void f() override { putchar('d'); } void g() { (*this).f(); } };
B::~B() { static_cast<D*>(this)->g(); }
int main() { { D d; } putchar('\n'); return 0; }
