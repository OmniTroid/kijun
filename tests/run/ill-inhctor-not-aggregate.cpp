// expect: ill-formed
// [dcl.init.aggr]/1, [dcl.init.list]/3.7: D, with inherited constructors, is not an aggregate, so {1, 2} selects
// a constructor of two parameters, which there is none of
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; int x; };
int main() { D d{1, 2}; return d.x; }
