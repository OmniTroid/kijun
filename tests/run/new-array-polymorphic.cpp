// expect: exit 2
// [expr.new]/24, [expr.delete]/5, [class.virtual] (S64): elements of a polymorphic class: each constructed with its record of the
// dynamic type, a virtual call through a pointer to a base class subobject of an element, each destroyed by its own destructor
extern "C" int putchar(int);
struct B { virtual int f() { return 1; } virtual ~B() { putchar('b'); } };
struct D : B { int f() override { return 2; } ~D() { putchar('d'); } };
int main() { int n = 2; D* p = new D[n]; B* b = &p[1]; int v = b->f(); delete[] p; return v; }
