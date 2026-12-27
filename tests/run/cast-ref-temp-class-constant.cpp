// expect: exit 0
// [expr.const.core]/2, [class.temporary]/4: a class temporary created within a constant expression, read by its member
// (S48; before S48 a stop)
struct S { int v; };
static_assert(static_cast<const S&>(S{5}).v == 5);
int main() { return 0; }
