// expect: exit 5
// [expr.const.core]/2, [class.bit]/4: a bit-field of a class temporary read in a constant expression, a value that does
// not fit reduced as a store reduces it (MODEL.md 14 [I]); S49, before not in the reference yet
struct S { int v; unsigned b : 3; int s : 3; };
static_assert(S{1, 5}.b == 5);
static_assert(S{1, 13}.b == 5 && S{1, 0, 4}.s == -4);
int main() { return S{1, 5}.b; }
