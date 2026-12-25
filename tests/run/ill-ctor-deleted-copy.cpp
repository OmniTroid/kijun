// expect: ill-formed
// [dcl.fct.def.delete]/2: the deleted copy constructor
struct S { S() {} S(const S&) = delete; }; int main() { S a; S b = a; return 0; }
