// expect: ill-formed: line 4: every declaration of 'S' contains the constexpr specifier if one does ([dcl.constexpr]/1)
// [dcl.constexpr]/1: a constexpr declaration in the class and an explicitly-defaulted definition outside it without the specifier (S86)
struct S { constexpr S(); };
S::S() = default;
int main() {}
