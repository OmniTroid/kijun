// expect: exit 0
// [class.dtor]/13, /16 (S61): an explicit call for a variant member destroys it, its destructor's body first, then its member;
// another member is then made active by assignment
extern "C" int putchar(int);
struct M { M() {} ~M() { putchar('m'); } };
struct X { M m; X() {} ~X() { putchar('x'); } };
union U { X x; int i; U() : x() {} ~U() {} };
int main() { U u; u.x.~X(); putchar('|'); u.i = 0; return u.i; }
