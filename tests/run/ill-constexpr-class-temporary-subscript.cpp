// expect: ill-formed
// [expr.const.core]/2, [expr.sub]/1, [expr.add]/4: a subscript out of the bounds of a class temporary's array member
struct A { int a[3]; };
static_assert(A{{1, 2}}.a[3] == 0);
int main() { return 0; }
