// expect: ill-formed
// [class.static.data]/4, [expr.const.core]/2: the initializer of a const static data member of
// integral type in its class is a constant expression; a call of a function that is not constexpr is
// not one
struct S { static int f() { return 1; } static const int n = S::f(); };
int main() { return S::n; }
