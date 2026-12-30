// expect: exit 1
// [basic.life]/6: a placement new-expression into the storage of an object within its lifetime ends that lifetime without
// invoking its destructor; block exit destroys the new object ("ccd")
#include <new>
extern "C" int putchar(int);
struct S { int v; S() : v(1) { putchar('c'); } ~S() { putchar('d'); } };
int main() { S s; new (&s) S; return s.v; }
