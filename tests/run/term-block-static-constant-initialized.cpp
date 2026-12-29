// expect: exit 0
// prints 1a3t30
// [basic.start.static]/2, [basic.start.term]/4: t is constant-initialized (T{3}, an aggregate) but destroyed as if dynamically
// initialized: deemed constructed when control first passes through its declaration, during a's destruction, and destroyed
// when that destruction completes (MODEL.md 14's S59 [I])
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('t'); putchar('0' + v); } };
struct A { ~A() { static T t{3}; putchar('a'); putchar('0' + t.v); } };
struct C { char k; ~C() { putchar(k); } };
C c0{'0'}; A a; C c1{'1'};
int main() {}
