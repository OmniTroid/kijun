// expect: ill-formed
// [dcl.init.general]/9: a reference member default-initialized by a constructor
struct S { int& r; S() {} }; int main() { S a; return 0; }
