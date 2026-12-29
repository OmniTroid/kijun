// expect: undefined: control passes through the definition of a block variable with static storage duration that has been destroyed [basic.start.term]/5
// [basic.start.term]/4, /5: b is first initialized during a's destruction and destroyed when it completes; c0's destructor,
// run after, passes through b's definition. Clang and GCC do not diagnose it.
extern "C" int putchar(int);
struct B { int v; B() : v(1) {} ~B() { putchar('b'); } };
int use() { static B b; return b.v; }
struct C { ~C() { putchar('c'); use(); } };
struct A { ~A() { use(); putchar('a'); } };
C c0; A a;
int main() {}
