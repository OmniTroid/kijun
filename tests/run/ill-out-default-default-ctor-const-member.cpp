// expect: ill-formed: line 4: the default constructor of 'S' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.default.ctor]/2)
// [dcl.fct.def.default]/5, [class.default.ctor]/2: a const member that is not const-default-constructible, without a brace-or-equal-initializer (S86)
struct S { const int c; S(); };
S::S() = default;
int main() {}
