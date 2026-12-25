// expect: not in the reference yet
// [dcl.constexpr]: a constexpr function
constexpr int f() { return 3; }
int main() { return f(); }
