// expect: exit 21
// [intro.execution]/5, [dcl.init.aggr]/6, [class.temporary]/4: `D d{};` is aggregate initialization
// ([dcl.init.list]/3), and evaluating the default member initializer of y is part of the full-expression
// of the init-declarator, so the temporary S() is destroyed at its end, after m is initialized: M() records
// 2, then ~S() records 1
int seq = 0;
struct S { int v = 1; ~S() { seq = seq * 10 + 1; } };
struct M { M() { seq = seq * 10 + 2; } };
struct D { int y = S().v; M m; };
int main() { { D d{}; } return seq; }
