// expect: ill-formed
// [expr.const.core]/2: a modification through a pointer parameter of an object whose lifetime did not begin within the
// evaluation
int g = 0;
constexpr int set(int* p) { *p = 1; return 1; }
static_assert(set(&g) == 1);
int main() { return 0; }
