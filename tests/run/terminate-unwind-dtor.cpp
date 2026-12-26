// expect: terminate
// [except.throw]/9 note, [except.terminate]/2: during the unwinding for one exception, a destructor's body
// is left by another: the stack is unwound up to that destructor (the policy), and no further: b and y are
// destroyed, a is not; with --terminate-unwind full, S's own s too.
extern "C" int putchar(int);
struct T { char c; ~T() { putchar(c); } };
void g() { T y{'y'}; throw 1; }
struct S { ~S() { T s{'s'}; g(); } };
int main() { try { T a{'a'}; S s; T b{'b'}; throw 2; } catch (...) { return 2; } return 0; }
