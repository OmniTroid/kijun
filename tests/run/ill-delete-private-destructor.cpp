// expect: ill-formed
// [expr.delete]/5 (S63): "The destructor shall be accessible from the point where the delete-expression appears"
class S { ~S() {} public: S() {} };
int main() { S* p = new S; delete p; return 0; }
