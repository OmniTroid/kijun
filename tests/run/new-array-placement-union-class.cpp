// expect: exit 7
// [class.union.general]/6, [basic.life]/9 (S66): an array placement new-expression creating objects of a class with a
// user-provided constructor and destructor in place of a union's array member, which becomes active; their destructors called
// explicitly (`c3c4d4d3`)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
union U { S a[2]; long l; U() : l(0) {} ~U() {} };
int main() { U u; S* p = new (u.a) S[2]{S(3), S(4)}; int r = p[0].v + u.a[1].v; p[1].~S(); p[0].~S(); return r; }
