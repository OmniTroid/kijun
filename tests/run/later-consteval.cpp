// expect: not in the reference yet
// [dcl.constexpr]: an immediate function
consteval int f() { return 3; }
int main() { return f(); }
