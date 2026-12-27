// expect: ill-formed
// [dcl.init.aggr]/6: a reference member that is not explicitly initialized and has no default member initializer
struct M { int v; };
struct T { int k; const M& m; };
int main() { T t{1}; return 0; }
