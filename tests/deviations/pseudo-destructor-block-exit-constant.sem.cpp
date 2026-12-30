// expect: exit 0
// [expr.call]/4, [stmt.dcl]/2, [expr.const.core]/2 (S61; MODEL.md 9.1 [I], docs/UNCLEAR.md): a pseudo-destructor call ends
// the lifetime of an automatic object of scalar type, whose block then exits; no destructor is invoked at the exit and no rule
// makes the exit undefined, so the call is a constant expression
using I = int;
constexpr int f() { int i = 1; i.~I(); return 0; }
static_assert(f() == 0);
int main() { return f(); }
