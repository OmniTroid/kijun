// expect: exit 0
// [expr.const.const]/2, [expr.const.core]/2 (S92): a constexpr pointer to a constexpr function, compared and called in
// constant expressions; a constexpr function taking a pointer to function and calling it
constexpr int g(int x) { return x; }
constexpr int h(int x) { return -x; }
constexpr int (*cp)(int) = g;
static_assert(cp == &g && cp != &h && cp != nullptr);
static_assert(cp(3) == 3);
constexpr int app(int (*f)(int), int v) { return f(v); }
static_assert(app(g, 4) == 4 && app(&h, 5) == -5);
int main() { return app(cp, 0); }
