// expect: ill-formed
// [dcl.constexpr]/1: a declaration with constexpr after one without it
int f();
constexpr int f() { return 1; }
int main() { return f() - 1; }
