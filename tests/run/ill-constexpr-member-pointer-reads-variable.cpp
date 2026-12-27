// expect: ill-formed
// [expr.const.core]/2: `s.*pm` reads a member of an object that is not usable in constant expressions
struct S { int a; int b; } s;
constexpr int S::* pm = &S::b;
static_assert(s.*pm == 0);
int main() { return 0; }
