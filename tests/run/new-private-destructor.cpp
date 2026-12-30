// expect: exit 0
// [expr.new]/26 (S63): a new-expression creating an object that is not an array potentially invokes no destructor, so the
// class's private destructor is no obstacle ([class.dtor]/14)
class S { ~S() {} public: S() {} };
int main() { S* p = new S; (void)p; return 0; }
