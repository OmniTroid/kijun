// expect: exit 3
// [expr.const.init]/2, /3, [dcl.constexpr]/6: a constexpr pointer at block scope to an automatic variable of the same
// function, the result of a call of a constexpr function (S54)
constexpr const int* id(const int* p) { return p; }
int main() { constexpr int x = 3; constexpr const int* q = id(&x); return *q; }
