// expect: ill-formed
// [class.dtor]/7 (S60, its second rule for unions): a variant member with a default member initializer of a class type
// whose destructor is not trivial makes the union's defaulted destructor deleted
struct S { S() {} ~S() {} int v = 7; };
union U { S s = S(); int i; };
int main() { U u; return u.s.v; }
