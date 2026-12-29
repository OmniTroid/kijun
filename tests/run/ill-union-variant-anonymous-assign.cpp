// expect: ill-formed
// [class.copy.assign]/7 (S60): the same for the copy assignment operator of a class with an anonymous union member
struct S { S() {} S& operator=(const S&) { return *this; } ~S() {} };
struct X { union { S s; int i; }; X() : i(2) {} ~X() {} };
int main() { X x, y; y = x; return y.i; }
