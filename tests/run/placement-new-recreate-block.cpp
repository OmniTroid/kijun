// expect: exit 1
// [basic.life]/10, /11: an explicit destructor call ends the lifetime of a block variable, a placement new-expression
// creates an object of its type in its storage, which its name then refers to, and the implicit destructor call at block
// exit destroys that object, which occupies the storage: defined ("cdcd")
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(1) { putchar('c'); } ~S() { putchar('d'); } };
int main() { S s; s.~S(); new (&s) S; return s.v; }
