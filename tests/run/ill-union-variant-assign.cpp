// expect: ill-formed
// [class.copy.assign]/7 (S60): the defaulted copy assignment operator of a union is deleted when a variant member's selected
// assignment operator is not trivial
struct S { S() {} S& operator=(const S&) { return *this; } ~S() {} };
union U { S s; int i; U() : i(1) {} ~U() {} };
int main() { U u, v; v = u; return v.i; }
