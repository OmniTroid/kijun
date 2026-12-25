// expect: exit 6
// [dcl.init.aggr]/4: the initializer-clauses before the designated ones appertain to base classes
struct A { int a1, a2; }; struct B : A { int b; }; int main() { B v = B{A{1, 2}, .b = 3}; return v.a1 + v.a2 + v.b; }
