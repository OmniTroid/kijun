// expect: terminate
// [except.handle]/7: an exception from a function a destructor calls, leaving the destructor's body.
void g() { throw 1; }
struct S { ~S() { g(); } };
int main() { try { S s; } catch (...) { return 2; } return 0; }
