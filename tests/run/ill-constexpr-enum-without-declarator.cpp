// expect: ill-formed
// [dcl.constexpr]/1: an enum-specifier with constexpr and no declarator declares no variable
int main() { constexpr enum E { a }; return 0; }
