// expect: ill-formed
// [class.dtor]/14, [dcl.fct.def.delete]/2 (S61): an explicit call of a deleted destructor is ill-formed
struct S { S() {} ~S() = delete; };
union U { S s; int i; U() : i(0) {} ~U() {} };
int main() { U u; u.s.~S(); return 0; }
