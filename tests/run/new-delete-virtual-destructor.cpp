// expect: exit 2
// [expr.delete]/3, /5, /10 (S63): a pointer to a base class subobject whose class has a virtual destructor: the destructor
// of the dynamic type, the final overrider ([class.dtor]/16), destroys the most derived object, its virtual base class
// subobject included ([class.dtor]/13)
extern "C" int putchar(int);
struct B { virtual ~B() { putchar('b'); } virtual int f() { return 1; } };
struct D : B { ~D() { putchar('d'); } int f() { return 2; } };
struct V { virtual ~V() { putchar('v'); } };
struct E : virtual V { ~E() { putchar('e'); } };
int main() { B* p = new D; int r = p->f(); delete p; V* q = new E; delete q; return r; }
