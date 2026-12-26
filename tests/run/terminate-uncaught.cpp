// expect: terminate
// [except.handle]/8: no handler matches: std::terminate; the output written before it stays. Whether the
// stack is unwound first is implementation-defined (the policy: not, as on the Itanium C++ ABI).
extern "C" int putchar(int);
struct S { ~S() { putchar('~'); } };
int main() { S s; putchar('a'); throw 1; }
