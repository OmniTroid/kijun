// expect: not in the reference yet
// [class.temporary]/6, [expr.const.init]/1: a constexpr reference bound to the temporary its initializer, a call of a
// constexpr function returning a prvalue, materializes and extends (S53 stops: the result points into a temporary a
// reference extends within the evaluation)
constexpr int f() { return 4; }
constexpr const int& r = f();
static_assert(r == 4);
int main() { return 0; }
