// expect: undefined: a member function called for a member of a union that has no active member [basic.life]/7
// [class.dtor]/18, [basic.life]/7 (S61): a second explicit call for a variant member, its union without an active member after the
// first
extern "C" int putchar(int);
struct S { S() {} ~S() { putchar('s'); } };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.~S(); u.s.~S(); return 0; }
