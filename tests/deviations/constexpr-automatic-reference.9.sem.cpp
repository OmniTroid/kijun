// expect: exit 3
// [expr.const.init]/2, /3, [dcl.constexpr]/6: a constexpr reference at block scope to an automatic variable of the same
// function, the reference result of a call of a constexpr function (S54)
constexpr const int& idr(const int& p) { return p; }
int main() { constexpr int x = 3; constexpr const int& r = idr(x); return r; }
