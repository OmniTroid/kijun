// expect: exit 0
// [basic.life]/1, /5 (S67): operator delete deallocates storage an object a placement new-expression created still occupies: its
// lifetime ends with the storage's duration, its destructor not called, which is not undefined since nothing depends on its
// side effects
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { void* p = operator new(sizeof(S)); new (p) S(1); operator delete(p); return 0; }
