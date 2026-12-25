// expect: exit 10
// [dcl.init.aggr]/4: each initializer-clause before the designated ones appertains to a base class
// subobject, in order; /5: the members follow
struct A { int a; };
struct B { int b; };
struct C : A, B { int c; };
int main() { C v{A{1}, B{2}, .c = 7}; return v.a + v.b + v.c; }
