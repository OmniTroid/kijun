// expect: undefined: a member function called for a member of a union that is not its active member [basic.life]/7
// [class.dtor]/16, [basic.life]/7 (S61): the destructor of a union member that is not its active member: no object of its
// class is there
extern "C" int putchar(int);
struct S { S() {} ~S() { putchar('s'); } };
struct T { T() {} ~T() { putchar('t'); } };
union U { S s; T t; U() : s() {} ~U() {} };
int main() { U u; u.t.~T(); return 0; }
