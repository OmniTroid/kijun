// expect: exit 0
// [dcl.constexpr]/4, [expr.call]/7: in the constant evaluation of f(), the parameter of g, of a class with a
// constexpr destructor that is not trivial, is destroyed where the run-time invocation destroys it, at the end of the
// full-expression containing the call (the policy's `itanium`, Clang's and GCC's binaries): 2, 3, then ~P's 1 (S55)
struct P { int* log; constexpr ~P() { *log = *log * 10 + 1; } };
constexpr int g(P p, int* r) { *r = *r * 10 + 2; return p.log == r ? 0 : 1; }
constexpr int f() { int r = 0; (g(P{&r}, &r), r = r * 10 + 3); return r; }
constexpr int v = f();
int main() { return v == 231 ? 0 : 1; }
