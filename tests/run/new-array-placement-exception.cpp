// expect: exit 0
// [expr.new]/27, [except.ctor]/3, [new.delete.placement]/9, /10 (S66): the second element's constructor throws: the first element
// is destroyed, operator delete[](void*, void*) is called (no action), and the exception propagates; the storage, an array
// new-expression's, then holds no object, and is never deallocated (`c5c6c1d1h`)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { if (x == 2) throw 1; putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() { S* buf = new S[2]{S(5), S(6)}; try { new (buf) S[2]{S(1), S(2)}; } catch (int) { putchar('h'); } return 0; }
