// expect: exit 0
// prints 1abe0
// [stmt.dcl]/3, [basic.start.term]/4: a chain: b is first initialized during a's destruction, e during b's; each is destroyed
// when the destruction during which it was constructed completes, before c0's (MODEL.md 14's S59 [I])
extern "C" int putchar(int);
struct E { ~E() { putchar('e'); } };
struct B { ~B() { static E e; putchar('b'); } };
struct A { ~A() { static B b; putchar('a'); } };
struct C { char k; ~C() { putchar(k); } };
C c0{'0'}; A a; C c1{'1'};
int main() {}
