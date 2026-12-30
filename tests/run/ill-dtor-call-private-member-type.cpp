// expect: ill-formed
// [basic.lookup.qual.general]/4, [class.access.general]/4 (S61): the type-name after `~` found by the search in the class is a
// private member there
struct S { S() {} ~S() {} private: typedef S M; };
union U { S s; int i; U() : s() {} ~U() {} };
int main() { U u; u.s.~M(); return 0; }
