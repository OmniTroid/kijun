// expect: ill-formed
// [dcl.constexpr]/1: constexpr after a class-specifier with no declarator declares no variable
struct S { int a; } constexpr;
int main() { return 0; }
