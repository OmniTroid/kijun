// expect: ill-formed
// [dcl.constexpr]/1: a declaration without constexpr after one with it
constexpr int f();
int f() { return 1; }
int main() { return f() - 1; }
