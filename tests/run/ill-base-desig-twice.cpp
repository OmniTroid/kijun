// expect: ill-formed
// [dcl.init.aggr]/4: the base class subobject initialized by an initializer-clause and by a designator
struct A { int a1, a2; }; struct B : A { int b; }; int main() { B v = B{A{}, .a2 = 1, .b = 3}; return v.b; }
