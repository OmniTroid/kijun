// expect: not in the reference yet
// [basic.start.static]/2: a variable with static storage duration initialized by a call of a constexpr function may be constant-initialized, which the order of initialization shows (Clang and GCC: 5)
int g();
int y = g();
constexpr int f() { return 5; }
int x = f();
int g() { return x; }
int main() { return y - 5; }
