// expect: ill-formed
// [expr.const.core]/2: a modification through a reference parameter of a member of a constexpr object, whose lifetime
// did not begin within the evaluation (the object is also const, [dcl.type.cv]/4)
struct S { int v; };
S s{1};
constexpr int f(S& x) { x.v = 2; return x.v; }
static_assert(f(s) == 2);
int main() { return 0; }
