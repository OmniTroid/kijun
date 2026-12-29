// expect: undefined
// [basic.life]/1, /7, [class.union.general]/5 (S60): after another member became active, the class-type member is no longer
// within its lifetime, its destructor not run
struct S { S() {} ~S() {} int g() const { return 4; } };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.i = 1; return u.s.g(); }
