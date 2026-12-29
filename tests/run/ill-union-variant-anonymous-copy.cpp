// expect: ill-formed
// [class.copy.ctor]/10 (S60): a variant member of an anonymous union member whose copy constructor is not trivial makes the
// anonymous union's copy constructor deleted, and so the enclosing class's
struct S { S() {} S(const S&) {} ~S() {} };
struct X { union { S s; int i; }; X() : i(2) {} ~X() {} };
int main() { X x; X y = x; return y.i; }
