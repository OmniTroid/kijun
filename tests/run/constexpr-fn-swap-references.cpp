// expect: exit 210
// [expr.const.core]/2: a swap of two locals of the evaluation through references, and a reference returned and
// modified: modifications of objects whose lifetime began within the evaluation (S53)
constexpr void swap(int& a, int& b) { int t = a; a = b; b = t; }
constexpr int& pick(int& a, int& b, bool first) { return first ? a : b; }
constexpr int f() { int x = 1, y = 2; swap(x, y); pick(x, y, false) = 10; return x * 100 + y; }
static_assert(f() == 210);
int main() { return f(); }
