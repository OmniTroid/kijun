// expect: not in the reference yet
// [dcl.constexpr]/2: a constexpr function declared at block scope
int main() { constexpr int f(); return 0; }
constexpr int f() { return 1; }
