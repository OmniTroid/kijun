// expect: exit 0
// [class.dtor]/13, /16 (S61): an explicit call of the most derived object's destructor destroys its virtual base class
// subobject after its other subobjects
extern "C" int putchar(int);
struct V { ~V() { putchar('v'); } };
struct B : virtual V { ~B() { putchar('b'); } };
struct D : B { ~D() { putchar('d'); } };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; u.d.~D(); putchar('|'); u.i = 0; return u.i; }
