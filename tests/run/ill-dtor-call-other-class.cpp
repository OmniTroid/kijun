// expect: ill-formed
// [basic.lookup.qual.general]/4 (S61): the type-name after `~` does not denote the object expression's class
struct S { ~S() {} };
struct T {};
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.~T(); return 0; }
