// expect: exit 20
// [expr.ref]/5, [class.member.lookup]/4: `s.x` and `s.B::x` in the definition of S find the member of
// its base class B, which the class-head of S gives ([class.derived.general]/2); `s.y` its own
struct B { long x; };
struct S : B { int y; static S s; static const int n = sizeof(s.x) + sizeof(s.B::x) + sizeof(s.y); };
int main() { return S::n; }
