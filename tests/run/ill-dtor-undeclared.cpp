// expect: ill-formed
// [dcl.meaning.general]/3: a destructor defined outside a class that declares none
struct S { }; S::~S() {} int main() { return 0; }
