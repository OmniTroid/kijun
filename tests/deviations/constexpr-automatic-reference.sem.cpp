// expect: exit 3
// [dcl.constexpr]/6 (its example `constexpr int& ar = x;`), [expr.const.init]/2, /3: a constexpr reference at
// block scope to an automatic variable of the same function, constexpr-representable there
int main() { int x = 2; constexpr int& ar = x; ar = 3; return x; }
