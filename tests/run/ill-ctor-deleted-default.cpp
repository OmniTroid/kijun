// expect: ill-formed
// [dcl.fct.def.delete]/2: the deleted default constructor
struct S { S() = delete; }; int main() { S a; return 0; }
