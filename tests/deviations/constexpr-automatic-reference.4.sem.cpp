// expect: exit 0
// [expr.const.init]/3, [dcl.constexpr]/6: a constexpr aggregate with automatic storage duration whose reference member
// binds a temporary extended to its lifetime, constexpr-referenceable from the same function (P2686R5; S44)
struct T { const int& m; };
int main() { constexpr T t{1}; return 0; }
