// expect: ill-formed
// [dcl.constexpr]/1: a block-scope declaration without constexpr of a constexpr function
constexpr int f() { return 1; }
int main() { int f(); return f() - 1; }
