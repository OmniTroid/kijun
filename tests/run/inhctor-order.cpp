// expect: exit 0
// expect rtl: exit 0
// [class.inhctor.init]/1: the complete initialization is a single function call: the parameters of the inherited
// constructor are initialized in the order the policy gives ([expr.call]/8), once, before any part of D
extern "C" int putchar(int);
struct B { B(int, int) { putchar('B'); } };
struct C { C() { putchar('C'); } };
int g(char c) { putchar(c); return 0; }
struct D : C, B { using B::B; };
int main() { D d(g('a'), g('b')); putchar('\n'); return 0; }
