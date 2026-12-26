// expect: terminate
// [except.spec]/8: a destructor's exception specification is non-throwing; [except.handle]/7: the search
// for a handler leaves its body: std::terminate, though main has a handler.
extern "C" int putchar(int);
struct S { ~S() { throw 1; } };
int main() { try { S s; } catch (...) { return 2; } return 0; }
