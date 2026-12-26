// expect: ill-formed
// [except.throw]/5: copy-initialization of S from an lvalue of type const S must be well-formed, though
// the prvalue S() initializes the exception object itself; S's copy constructor is deleted.
struct S { S() {} S(const S&) = delete; };
int main() { try { throw S(); } catch (S&) { return 0; } return 1; }
