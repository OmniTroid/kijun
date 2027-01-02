// expect: exit 0
// [dcl.init.aggr]/1, [dcl.init.general]/9 (S91): a class with a user-declared (defaulted) move constructor is not an aggregate;
// `S s{}` value-initializes it, zero-initializing it first (its default constructor is not user-provided)
struct S { int v; S() = default; S(S&&) = default; };
S g;
int main() { S s{}; return s.v + g.v; }
