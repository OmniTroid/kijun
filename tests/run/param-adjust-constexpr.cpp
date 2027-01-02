// expect: exit 8
// [dcl.fct]/5, [expr.const.core] (S93): constexpr functions with an array parameter and a function parameter, evaluated
// in static_assert
constexpr int sum(const int a[], int n) { int s = 0; for (int i = 0; i < n; ++i) s += a[i]; return s; }
constexpr int twice(int x) { return 2 * x; }
constexpr int ap(int h(int), int v) { return h(v); }
constexpr int xs[3] = {1, 2, 3};
static_assert(sum(xs, 3) == 6);
static_assert(ap(twice, 4) == 8);
int main() { return sum(xs, 3) + ap(twice, 1); }
