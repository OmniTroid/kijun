// expect: ill-formed
// [dcl.constexpr]/1: a block-scope declaration without constexpr, then a definition with it
int main() { int f(); return 0; }
constexpr int f() { return 1; }
