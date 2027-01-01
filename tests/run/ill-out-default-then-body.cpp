// expect: ill-formed: line 5: redefinition of 'S'
// [basic.def.odr]/1: a definition with a body after an explicitly-defaulted definition outside the class (S86)
struct S { S(const S&); S() {} };
S::S(const S&) = default;
S::S(const S&) {}
int main() {}
