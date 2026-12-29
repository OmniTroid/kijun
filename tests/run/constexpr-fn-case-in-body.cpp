// expect: exit 2
// [stmt.label]/2: case labels calling a constexpr function inside a constexpr function's body, itself evaluated in a
// static_assert-declaration (S52)
constexpr int k(int i) { return i * 3; }
constexpr int f(int x) { switch (x) { case k(1): return 1; case k(2): return 2; default: return 0; } }
static_assert(f(6) == 2 && f(3) == 1 && f(4) == 0);
int main() { return f(6); }
