// expect: exit 3
// [conv.ptr]/3, [basic.start.static]/2: the conversion to the second base class of D, at a nonzero offset, and to a
// base class of a base class are constant initialization; the earlier dynamic initialization of x reads their
// values (S46).
struct A { int a; };
struct B { int b; };
struct C : A { int c; };
struct D : C, B { int d; };
int f();
int x = f();
D d;
B* pb = &d;
A* pa = &d;
int f() { return (pb == static_cast<B*>(&d)) + 2 * (pa == static_cast<A*>(&d)); }
int main() { return x; }
