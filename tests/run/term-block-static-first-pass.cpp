// expect: exit 0
// prints cabc
// [stmt.dcl]/3, /4, [basic.start.term]/1, /4, [dcl.init.general]/21: b is first initialized during the destruction of a, so
// its deemed construction strongly happens after that of every object whose destruction has begun; it is destroyed when a's
// destruction completes, before c0's, which has not begun (MODEL.md 14's S59 [I]; before S59 a limit of the machine)
extern "C" int putchar(int);
struct B { ~B() { putchar('b'); } };
struct A { ~A() { static B b; putchar('a'); } };
struct C { ~C() { putchar('c'); } };
C c0; A a; C c1;
int main() {}
