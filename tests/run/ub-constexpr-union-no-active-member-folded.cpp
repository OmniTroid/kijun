// expect: undefined
// [basic.life]/8, [class.union.general]/2: `a` is constant-initialized by the folded form of its constexpr constructor's
// initialization, which leaves the anonymous union without an active member (TExpr.endActive, S57; before, the constant
// evaluation stopped); reading `a.i` at run time accesses a member of a union that has no active member
struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
A a;
int main() { return a.i; }
