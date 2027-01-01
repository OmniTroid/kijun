// expect: ill-formed: line 5: the default constructor of 'S' explicitly defaulted after its first declaration is implicitly defined as deleted ([dcl.fct.def.default]/5, [class.default.ctor]/2)
// [dcl.fct.def.default]/5, [class.default.ctor]/2: a member whose destructor is inaccessible from the defaulted default constructor (S86)
class M { ~M(); public: M() {} };
struct S { M m; S(); };
S::S() = default;
int main() {}
