// expect: exit 3
// [dcl.init.list]/3.1, example: a designator names a member of either of two base classes, the
// associated elements in non-decreasing element order; [dcl.init.aggr]/4, /5
struct A { int x; int y; int z; };
struct C { int p; int x; };
struct D : A, C { };
int main() { D g{.y = 1, .p = 2}; return g.y + g.p + g.z + g.A::x + g.C::x; }
