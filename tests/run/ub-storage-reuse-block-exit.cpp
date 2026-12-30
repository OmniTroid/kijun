// expect: undefined
// [basic.life]/11 (S69): at block exit the implicit destructor call of an automatic object of a class with a non-trivial
// destructor whose storage a float occupies, no object of the original type there ([basic.life]/11's example with a float)
#include <new>
extern "C" int putchar(int);
struct S { int x; S() : x(1) {} ~S() { putchar('~'); } };
int main() { { S s; new (&s) float(1); } return 0; }
