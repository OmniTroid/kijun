// expect: ill-formed
// [over.match.funcs.general]/5: f() is a prvalue, so the `&`-qualified operator is not viable (S89)
struct S { int v; S& operator=(const S&) & = default; };
S f() { return S{3}; }
int main() { S b{2}; f() = b; return 0; }
