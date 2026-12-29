// expect: ill-formed
// [expr.const.init]/6, /7: a const integer variable whose initializer calls a constexpr function that is not constant is
// not constant-initialized, so not usable in constant expressions (S52)
int n = 2;
constexpr int f() { return n; }
const int k = f();
enum E { e = k + 1 };
int main() { return 0; }
