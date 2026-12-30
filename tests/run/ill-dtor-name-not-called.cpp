// expect: ill-formed
// [expr.ref]/8.3, [expr.prim.id.dtor]/1 (S61): a destructor name is only the postfix-expression of a call
struct S { S() {} ~S() {} };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.~S; return 0; }
