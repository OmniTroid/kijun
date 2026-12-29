// expect: undefined
// [basic.life]/7, /8, [class.union.general]/2 (S60): a member function called for a variant member that is not the active
// member, though it reads no member (before S60 a non-virtual call there ran)
struct S { S() {} ~S() {} int g() const { return 4; } };
union U { S s; int i; U() : i(1) {} ~U() {} };
int main() { U u; return u.s.g(); }
