// expect: ill-formed
// [dcl.init.aggr]/4: a designated member of a base class that is not an aggregate base
struct N { int na; N(int v) : na(v) {} }; struct E : N { int e; }; int main() { E i{.na = 1, .e = 2}; return i.e; }
