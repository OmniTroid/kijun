// expect: not in the reference yet
// [expr.const.core]/2: a class temporary created within a constant expression; constant evaluation does not hold one
struct S { int v; };
static_assert(static_cast<const S&>(S{5}).v == 5);
int main() { return 0; }
