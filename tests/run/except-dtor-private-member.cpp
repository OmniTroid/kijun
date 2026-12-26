// expect: exit 3
// [except.throw]/5, [class.dtor]/14: the destructor of the exception object's class is potentially invoked
// in the context of the throw-expression ([I], MODEL.md 14), here a member function of the class, where
// the private destructor is accessible; the copy-initialization from an lvalue of type const S, checked in a
// context unrelated to S, uses the public copy constructor.
class S { ~S() {} public: S() {} static int g() { try { throw S(); } catch (S&) { return 3; } return 0; } };
int main() { return S::g(); }
