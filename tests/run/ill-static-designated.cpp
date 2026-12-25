// expect: ill-formed
// [dcl.init.aggr]/4: a designator names a non-static data member
struct S { int a; static int n; }; int S::n = 0; int main() { S s{.n = 1}; return s.a; }
