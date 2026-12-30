// expect: undefined: an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again [class.dtor]/18, [basic.life]/11
// [class.dtor]/13, /18 (S61): a member destroyed explicitly, then by the destructor of its object
extern "C" int putchar(int);
struct M { M() {} ~M() { putchar('m'); } };
struct X { M m; X() {} ~X() { putchar('x'); } };
union U { X x; int i; U() : x() {} ~U() {} };
int main() { U u; u.x.m.~M(); putchar('|'); u.x.~X(); return 0; }
