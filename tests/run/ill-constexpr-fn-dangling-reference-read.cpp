// expect: ill-formed
// [expr.const.core]/2, [basic.life]/8: reading the object a dangling reference result designates has undefined behavior
// (its storage ended with the call), so the condition is not a core constant expression
constexpr const int& f() { int x = 1; const int& q = x; return q; }
constexpr int g() { const int& r = f(); return r; }
static_assert(g() == 1);
int main() { return 0; }
