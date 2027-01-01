// expect: ill-formed: line 4: the copy assignment operator of 'S' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.copy.assign]/7)
// [dcl.fct.def.default]/5, [class.copy.assign]/7: a copy assignment operator explicitly defaulted after its first declaration that would be defined as deleted (a reference member) (S86)
struct S { int& r; S& operator=(const S&); };
S& S::operator=(const S&) = default;
int main() {}
