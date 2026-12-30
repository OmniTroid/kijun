// expect: exit 3
// [expr.const.core]/2 (S63): a const allocated type in a constant evaluation
constexpr int f() { const int* p = new const int(3); int v = *p; delete p; return v; }
static_assert(f() == 3);
int main() { return f(); }
