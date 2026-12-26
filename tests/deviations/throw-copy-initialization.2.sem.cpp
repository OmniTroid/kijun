// expect: ill-formed
// [except.throw]/5: in a context unrelated to S, its copy constructor is private.
class S { S(const S&); public: S() {} };
int main() { try { throw S(); } catch (S&) { return 0; } return 1; }
