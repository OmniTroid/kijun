// expect: ill-formed: line 4: every declaration of 'S' contains the constexpr specifier if one does ([dcl.constexpr]/1)
// [dcl.constexpr]/1: every declaration of a constexpr constructor contains the constexpr specifier, the explicitly-defaulted definition outside the class too (S86)
struct S { S(); };
constexpr S::S() = default;
int main() {}
