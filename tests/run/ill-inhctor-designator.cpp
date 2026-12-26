// expect: ill-formed
// [dcl.init.aggr]/1, [dcl.init.list]/3.1: a designated initializer for D, which is not an aggregate
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; int x; };
int main() { D d{.x = 1}; return d.x; }
