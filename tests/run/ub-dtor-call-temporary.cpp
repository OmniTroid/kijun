// expect: undefined: an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again [class.dtor]/18, [basic.life]/11
// [expr.prim.id.dtor]/3 (S61): `C().C::~C()`, a temporary destroyed explicitly and at the end of the full-expression
extern "C" int putchar(int);
struct C { ~C() { putchar('c'); } };
int main() { C().C::~C(); return 0; }
