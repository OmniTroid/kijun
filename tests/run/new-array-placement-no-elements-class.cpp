// expect: exit 0
// [expr.new]/8, [basic.life]/2 (S66, docs/UNCLEAR.md): an array placement new-expression of no elements of a class with a
// user-provided constructor and destructor ends no lifetime: the elements of the array its placement argument points to are
// destroyed at block exit (`cc=dd`)
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(0) {} S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int n = 0;
int main() { { S buf[2] = {S(1), S(2)}; S* p = new (buf) S[n]; putchar(p == buf ? '=' : '!'); } return 0; }
