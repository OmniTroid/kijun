// expect: ill-formed
// [dcl.constexpr]/1: constexpr before a class-specifier in a member-declaration with no declarator
struct O { constexpr struct S { int a; }; };
int main() { return 0; }
