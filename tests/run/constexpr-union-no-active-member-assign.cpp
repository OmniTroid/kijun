// expect: exit 5
// [class.union.general]/5: an assignment to a member of the folded object's union without an active member begins that
// member's lifetime (S57: TExpr.endActive at run time, as a constructor that initializes no variant member leaves it)
struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
A a;
int main() { a.i = 4; return a.i + a.k; }
