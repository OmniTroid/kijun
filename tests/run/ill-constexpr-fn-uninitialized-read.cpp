// expect: ill-formed
// [expr.const.core]/2, [basic.indet]/1, /2: a read of a local without an initializer, whose value is erroneous in this
// draft: erroneous behavior (S52)
constexpr int u() { int x; return x; }
static_assert(u() == 0);
int main() { return 0; }
