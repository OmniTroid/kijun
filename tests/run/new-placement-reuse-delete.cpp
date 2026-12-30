// expect: exit 2
// [basic.life]/9, /10, [expr.delete]/2 (S63): an explicit destructor call ends the lifetime of the object a new-expression
// created, a placement new-expression creates a new object in its storage, which the pointer then points to, and the
// delete-expression destroys it and deallocates the storage of dynamic storage duration (docs/UNCLEAR.md)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { S* p = new S(1); p->~S(); new (p) S(2); int v = p->v; delete p; return v; }
