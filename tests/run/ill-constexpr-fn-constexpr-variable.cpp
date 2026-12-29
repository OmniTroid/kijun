// expect: ill-formed
// [dcl.constexpr]/6: a constexpr variable whose initializer calls a constexpr function whose evaluation is not constant
// (S52)
constexpr int d(int x) { return 10 / x; }
constexpr int x = d(0);
int main() { return 0; }
