// expect: ill-formed
// [except.handle]/15: the handler's variable is copy-initialized from the exception object, by a deleted
// copy constructor.
struct S { S() {} S(const S&) = delete; };
int main() { try { } catch (S s) { } return 0; }
