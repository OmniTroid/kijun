// expect: exit 8
// [class.member.lookup]/4: a member of the base class is found from the member-specification of the
// derived class; [expr.prim.id.general]/4: named there in an unevaluated operand.
struct B { long a; };
struct S : B { static const int n = sizeof(a); };
int main() { return S::n; }
