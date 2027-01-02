// expect: ill-formed
// [expr.prim.id.unqual]/15, [except.throw]/2, /5 (S91): the move-eligible operand `s` is an xvalue, which `S(S&)` cannot bind,
// and `S` has no move constructor ([class.copy.ctor]/8), so no constructor initializes the exception object (nor, /5, from a
// const lvalue)
struct S { int v = 1; S() {} S(S& o) : v(o.v) {} };
void f() { S s; throw s; }
int main() { try { f(); } catch (S&) { return 0; } return 1; }
