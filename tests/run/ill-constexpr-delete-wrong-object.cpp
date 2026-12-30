// expect: ill-formed
// [expr.const.core]/2, [expr.delete]/2 (S63): the operand points to a member of the object created
struct S { int a, m; };
constexpr int f() { S* s = new S{1, 2}; delete &s->m; return 1; }
static_assert(f() == 1);
int main() { return 0; }
