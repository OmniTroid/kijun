// expect: terminate
// [except.handle]/7, [except.terminate]/2: the search for a handler leaves a destructor's body; whether, and
// how far, the stack is unwound before std::terminate is implementation-defined. The policy (MODEL.md 14):
// as on the Itanium C++ ABI, up to the destructor, whose own objects are not destroyed: "yx"; with
// --terminate-unwind full, its own too: "yxt".
extern "C" int putchar(int);
struct T { char c; ~T() { putchar(c); } };
void g() { T y{'y'}; throw 1; }
void h() { T x{'x'}; try { g(); } catch (char) { } }
struct D { ~D() { T t{'t'}; h(); } };
int main() { T o{'o'}; try { D d; } catch (...) { return 3; } return 0; }
