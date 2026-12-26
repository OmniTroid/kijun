// expect: ill-formed
// [except.handle]/15, [class.dtor]/14: the destructor of a handler's variable is potentially invoked, and
// is private.
class S { ~S() {} public: S() {} S(const S&) {} };
int main() { try { } catch (S s) { } return 0; }
