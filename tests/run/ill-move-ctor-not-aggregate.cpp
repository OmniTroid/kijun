// expect: ill-formed
// [dcl.init.aggr]/1 (S91): a user-declared move constructor, defaulted, makes the class not an aggregate
struct S { int v; S(S&&) = default; };
int main() { S s{1}; return s.v - 1; }
