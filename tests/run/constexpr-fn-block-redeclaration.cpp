// expect: exit 0
// [dcl.constexpr]/1: a block-scope declaration of a constexpr function defined before it, with the specifier
constexpr int f() { return 1; }
int main() { constexpr int f(); return f() - 1; }
