// expect: ill-formed: line 5: redefinition of 'S'
// [basic.def.odr]/1: an explicitly-defaulted definition is a definition, so a second one is a redefinition (S86)
struct S { S(); };
S::S() = default;
S::S() = default;
int main() {}
