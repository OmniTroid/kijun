// expect: exit 12
// [expr.prim.id.general]/4: a non-static data member named in an unevaluated operand
struct S { int m; double d; }; int main() { return sizeof(S::m) + sizeof(S::m + 42) + sizeof(S::d) - 8 + sizeof(&(S::m)) - 4; }
