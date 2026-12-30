// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/7 (S63): default-initialization of a const S without a user-provided default constructor
struct S { int x; ~S() {} };
int main() { const S* p = new const S; delete p; return 0; }
