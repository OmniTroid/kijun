// expect: exit 2
// [intro.object]/16, [expr.new]/10, [basic.life]/1, [class.dtor]/16 (S67): a placement new-expression creates the first object at
// the start of storage operator new returned, of dynamic storage duration; an explicit destructor call ends its lifetime and
// operator delete deallocates the storage
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S(1); int r = q->v; q->~S(); operator delete(p); return r + 1; }
