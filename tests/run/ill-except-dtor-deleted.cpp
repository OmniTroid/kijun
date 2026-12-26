// expect: ill-formed
// [except.throw]/5: the destructor of the exception object's class is potentially invoked, and deleted.
struct S { ~S() = delete; };
int main() { throw S(); }
