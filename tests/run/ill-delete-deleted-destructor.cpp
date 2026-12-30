// expect: ill-formed
// [expr.delete]/5, [class.dtor]/14 (S63): the destructor the delete-expression invokes is deleted
struct S { ~S() = delete; };
int main() { S* p = new S; delete p; return 0; }
