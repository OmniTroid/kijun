// expect: exit 0
// [over.match.funcs.general]/5: g() is an lvalue, so the `&`-qualified defaulted operator is viable (S89)
struct S { int v; S& operator=(const S&) & = default; };
S& g() { static S s{1}; return s; }
int main() { S b{2}; g() = b; return g().v == 2 ? 0 : 1; }
