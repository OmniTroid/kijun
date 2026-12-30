// expect: exit 0
// [expr.new]/11, [class.dtor]/16 (S67): an array of class objects a placement new-expression created in storage operator new
// returned, each element destroyed by an explicit destructor call
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() { void* p = operator new(sizeof(S) * 2); S* q = new (p) S[2]{S(1), S(2)}; q[1].~S(); q[0].~S(); operator delete(p); return 0; }
