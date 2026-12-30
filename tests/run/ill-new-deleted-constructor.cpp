// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/7 (S63): default-initialization calls the deleted default constructor
struct S { S() = delete; };
int main() { new S; return 0; }
