// expect: exit 0
// [expr.const.init]/7, [expr.const.core]/2: a constexpr pointer is usable in constant expressions, so reading it initializes another constexpr pointer
int g;
constexpr int* p = &g;
constexpr int* q = p;
int main() { return q == &g ? 0 : 1; }
