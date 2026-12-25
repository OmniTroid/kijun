// expect: ill-formed
// [dcl.init.general]/7: a const member of a type that is not const-default-constructible, default-initialized by a constructor
struct S { const int k; S() {} }; int main() { S a; return 0; }
