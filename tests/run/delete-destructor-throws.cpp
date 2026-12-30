// expect: terminate
// [expr.delete]/5, [except.spec]/8, [except.handle]/7 (S63): a destructor has a non-throwing exception specification, so an
// exception leaving the destructor the delete-expression invokes calls std::terminate
struct S { ~S() { throw 1; } };
int main() { S* p = new S; try { delete p; } catch (int) { return 1; } return 0; }
