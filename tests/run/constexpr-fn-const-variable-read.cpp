// expect: exit 2
// [expr.const.init]/6, /7: a const integer variable initialized by a call of a constexpr function is constant-initialized
// and usable in constant expressions, at block and namespace scope (S52)
constexpr int f(int v) { return v * 2; }
const int n = f(3);
int main() { const int x = f(1); enum { a = x, b = n }; static_assert(b == 6); return a; }
