// expect: ill-formed
// [dcl.init.list]/3.1, example: the lookup set for na finds NonAggr, which is not an aggregate base
// of E ([dcl.init.aggr]/4)
struct NonAggr { int na; NonAggr(int); };
struct X { };
struct E : X, NonAggr { int e; };
int main() { E i{.na = 1, .e = 2}; return 0; }
