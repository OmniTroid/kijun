// expect: exit 7
// [dcl.init.aggr]/4, /5: a designator names a member of a base class; the base class subobject is
// copy-initialized from the designated-initializer-list of the designators associated with it
struct A { int a1, a2; }; struct B : A { int b; }; struct C : B { int c; };
int main() { B v = B{.a2 = 2, .b = 3}; C w{.a1 = 1, .c = 1}; return v.a1 + v.a2 + v.b + w.a1 + w.a2 + w.b + w.c; }
