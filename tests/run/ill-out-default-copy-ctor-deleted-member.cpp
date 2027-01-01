// expect: ill-formed: line 5: the copy constructor of 'S' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.copy.ctor]/10)
// [dcl.fct.def.default]/5, [class.copy.ctor]/10: a member whose copy constructor is deleted (S86)
struct M { M() {} M(const M&) = delete; };
struct S { M m; S() {} S(const S&); };
S::S(const S&) = default;
int main() {}
