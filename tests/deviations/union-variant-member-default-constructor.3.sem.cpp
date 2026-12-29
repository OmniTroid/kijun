// expect: exit 2
// [class.default.ctor]/3, [class.union.general]/5 (S60): the union's default constructor is trivial ("either X is a union
// or"), so is that of a class with it as a member, and an assignment through such a member creates it (before S60 the
// subset called U's default constructor non-trivial, so the assignment created no member: undefined)
struct S { S() : v(1) {} int v; };
union U { S s; int i; };
struct C { U u; };
union V { C c; int k; };
int main() { V v; v.k = 1; v.c.u.i = 2; return v.c.u.i; }
