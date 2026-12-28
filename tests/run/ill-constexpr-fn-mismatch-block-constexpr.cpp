// expect: ill-formed
// [dcl.constexpr]/1: a block-scope declaration with constexpr of a function declared without it
int f() { return 1; }
int main() { constexpr int f(); return f() - 1; }
