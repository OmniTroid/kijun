// expect: ill-formed
// [class.copy.ctor]/10 (S60): the defaulted copy constructor of a union is deleted when a variant member's selected copy
// constructor is not trivial
struct S { S() {} S(const S&) {} ~S() {} };
union U { S s; int i; U() : i(1) {} ~U() {} };
int main() { U u; U v = u; return v.i; }
