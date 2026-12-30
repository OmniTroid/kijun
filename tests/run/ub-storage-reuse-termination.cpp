// expect: undefined
// [basic.life]/11 (S69): at termination, the implicit destructor call of an object with static storage duration of a class with
// a non-trivial destructor whose storage a float occupies
#include <new>
extern "C" int putchar(int);
struct S { int x; S() : x(1) {} ~S() { putchar('~'); } };
S g;
int main() { new (&g) float(1); return 0; }
