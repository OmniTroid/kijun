// expect: exit 21
// [intro.execution]/5, [dcl.init.aggr]/6: e is copy-initialized from {}, an aggregate initialization of E,
// whose default member initializer is part of the full-expression of `D d{};`
int seq = 0;
struct S { int v = 1; ~S() { seq = seq * 10 + 1; } };
struct M { M() { seq = seq * 10 + 2; } };
struct E { int y = S().v; };
struct D { E e; M m; };
int main() { { D d{}; } return seq; }
