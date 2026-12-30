// expect: ill-formed
// [class.dtor]/1 (S61): a destructor takes no arguments
struct S { S() {} ~S() {} };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.~S(1); return 0; }
