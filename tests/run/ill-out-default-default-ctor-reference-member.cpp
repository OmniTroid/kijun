// expect: ill-formed: line 4: the default constructor of 'S' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.default.ctor]/2)
// [dcl.fct.def.default]/5, [class.default.ctor]/2: a default constructor explicitly defaulted after its first declaration that would be defined as deleted (a reference member without a default member initializer) makes the program ill-formed (S86)
struct S { int& r; S(); };
S::S() = default;
int main() {}
