// expect: exit 4
// [expr.const.core]/2, [dcl.init.general]/9: a class temporary value-initialized by S(), with a default member
// initializer, read in a constant expression (S48)
struct S { int v = 4; int w; };
static_assert(S().v == 4 && S().w == 0);
int main() { return S().v; }
