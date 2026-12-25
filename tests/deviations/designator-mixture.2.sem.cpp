// expect: ill-formed
// [dcl.init.aggr]/4: a clause without a designator appertains to a member of the base class, not to the base class subobject
struct A { int a1, a2; }; struct B : A { int b; }; int main() { B v = {1, .b = 2}; return v.b; }
