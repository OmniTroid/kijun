// expect: exit 5
// [basic.start.static]/2: a variable with static storage duration initialized by a call of a constexpr function whose
// evaluation is a constant expression is constant-initialized, before any dynamic initialization: `g`, called by the
// earlier dynamic initialization of `y`, reads 5 (Clang and GCC: 5) (S52)
int g();
int y = g();
constexpr int f() { return 5; }
int x = f();
int g() { return x; }
int main() { return y; }
