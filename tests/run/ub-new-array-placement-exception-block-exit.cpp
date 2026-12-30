// expect: undefined
// [basic.life]/11, [expr.new]/27 (S66): after the initialization of the array an array placement new-expression creates in the
// storage of an automatic array ends by an exception, no object of the elements' class occupies the storage when the implicit
// destructor calls of the array's elements take place at block exit
#include <new>
extern "C" int putchar(int);
struct S { S(int x) { if (x == 2) throw 1; } ~S() { putchar('d'); } };
int main() { S buf[2] = {S(5), S(6)}; try { new (buf) S[2]{S(1), S(2)}; } catch (int) { putchar('h'); } return 0; }
