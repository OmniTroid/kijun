// expect: exit 3
// [conv.ptr]/3, [dcl.init.ref]/5, [basic.start.static]/2: an array element of a member of a static object converted
// to a base class of a base class, and a reference to a base class bound to another element, are constant
// initialization (S46).
struct A { int a; };
struct B : A { int b; };
struct D : B { int d; };
struct S { int z; D m[2]; };
int f();
int x = f();
S s;
A* p = &s.m[1];
const A& r = s.m[0];
int f() { return (p == static_cast<A*>(&s.m[1])) + 2 * (&r == static_cast<A*>(&s.m[0])); }
int main() { return x; }
