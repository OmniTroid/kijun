// expect: exit 0
// [class.dtor]/13 with a virtual destructor in a virtual base class: D's destructor body, then B's and
// A's (each as a base class subobject's, without V), then V's, by the most derived object's destructor,
// for a variable and for the elements of an array in the reverse order of their construction; M is
// polymorphic only through its virtual base class's destructor.
extern "C" int putchar(int);
struct V { virtual ~V() { putchar('v'); } };
struct A : virtual V { ~A() { putchar('a'); } };
struct B : virtual V { ~B() { putchar('b'); } };
struct D : A, B { ~D() { putchar('d'); } };
struct N { virtual ~N() { putchar('n'); } };
struct M : virtual N { int m = 0; };
int main() { { D d; } putchar('|'); { M m; } putchar('|'); { D ds[2]; } putchar('\n'); return 0; }
