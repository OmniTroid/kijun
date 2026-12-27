// expect: exit 3
// [expr.const.init]/2, /3, [dcl.constexpr]/6: a constexpr pointer at block scope to an automatic variable of the
// same function
int main() { int x = 2; constexpr int* p = &x; *p = 3; return x; }
