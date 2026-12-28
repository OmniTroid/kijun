// expect: not in the reference yet
// [dcl.constexpr]/6: a constexpr variable initialized by a call of a constexpr function
constexpr int f() { return 3; }
constexpr int x = f();
int main() { return x - 3; }
