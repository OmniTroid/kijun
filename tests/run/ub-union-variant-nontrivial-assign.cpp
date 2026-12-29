// expect: undefined
// [class.union.general]/5, [basic.life]/7 (S60): an assignment to a member that is not active by a user-provided assignment
// operator creates no member, so it calls a member function for an object outside its lifetime
struct S { S() {} ~S() {} S& operator=(const S&) { return *this; } int v = 7; };
union U { S s; int i; U() : i(1) {} ~U() {} };
int main() { U u; u.s = S(); return 0; }
