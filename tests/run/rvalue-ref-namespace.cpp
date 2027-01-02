// expect: exit 6
// [dcl.constexpr]/6, [expr.const.init]/4 (S90): a constexpr rvalue reference at namespace scope bound to a temporary it
// extends with static storage duration is constant-initialized; reading it at run time is fine
int&& r = 3;
constexpr int&& q = 3;
int main() { return r + q; }
