// expect: terminate
// [except.throw]/9 note, [except.handle]/7: a destructor invoked by stack unwinding exits via an exception.
struct S { ~S() { throw 1; } };
int main() { try { S s; throw 2; } catch (...) { return 2; } return 0; }
