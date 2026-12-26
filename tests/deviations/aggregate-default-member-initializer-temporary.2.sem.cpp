// expect: exit 21
// [intro.execution]/5, [dcl.init.aggr]/6: copy-list-initialization `D d = {};`, an aggregate initialization
int seq = 0;
struct S { int v = 1; ~S() { seq = seq * 10 + 1; } };
struct M { M() { seq = seq * 10 + 2; } };
struct D { int y = S().v; M m; };
int main() { { D d = {}; } return seq; }
