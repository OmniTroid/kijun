// expect: ill-formed
// [expr.ref]/5 (S61): an object expression of class type, and `~I` names the pseudo-destructor of `int`, not a member
struct S { S() {} ~S() {} };
using I = int;
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.I::~I(); return 0; }
