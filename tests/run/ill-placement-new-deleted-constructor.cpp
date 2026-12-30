// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/7: default-initialization calls the default constructor, which is deleted
#include <new>
struct S { S() = delete; S(int) {} };
int main() { S s(1); new (&s) S; return 0; }
