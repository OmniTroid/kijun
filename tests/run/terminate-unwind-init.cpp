// expect: terminate
// [basic.start.dynamic]/8, [except.handle]/8: the initialization of a non-block variable exits via an
// exception, no handler matching: the policy does not unwind the stack first (no output), as on the Itanium
// C++ ABI; with --terminate-unwind full: "yx".
extern "C" int putchar(int);
struct T { char c; ~T() { putchar(c); } };
int g() { T y{'y'}; throw 1; }
int h() { T x{'x'}; try { return g(); } catch (char) { } return 0; }
int v = h();
int main() { return v; }
