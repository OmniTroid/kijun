// expect: ill-formed
// [class.base.init]/13, [dcl.init.aggr]/6: aggregate initialization uses the default member initializer of a
// reference member that binds a temporary
struct M { int v; };
struct V { const M& m = M{1}; };
int main() { V v{}; return 0; }
