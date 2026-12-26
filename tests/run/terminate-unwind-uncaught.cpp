// expect: terminate
// [except.handle]/8, [except.terminate]/2: no handler matches; whether the stack is unwound before
// std::terminate is implementation-defined. The policy: not, as on the Itanium C++ ABI (no output); with
// --terminate-unwind full, every automatic object up to main's is destroyed first: "yxo".
extern "C" int putchar(int);
struct T { char c; ~T() { putchar(c); } };
void g() { T y{'y'}; throw 1; }
void h() { T x{'x'}; try { g(); } catch (char) { } }
int main() { T o{'o'}; try { h(); } catch (double) { } return 0; }
