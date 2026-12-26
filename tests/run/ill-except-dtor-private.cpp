// expect: ill-formed
// [except.throw]/5: the destructor of the exception object's class is potentially invoked, and private.
class S { ~S() {} public: S() {} };
int main() { throw S(); }
