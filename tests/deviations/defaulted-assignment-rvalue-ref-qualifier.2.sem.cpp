// expect: ill-formed
// [dcl.fct.def.default]/2: the same defaulted after its first declaration (S89)
struct S { int v; S& operator=(const S&) &&; };
S& S::operator=(const S&) && = default;
int main() { return 0; }
