// expect: exit 0
// [stmt.return]/6: a returned object whose reference member binds an lvalue a function returns is not bound to a
// temporary expression, though the operand creates an aggregate temporary whose reference member binds one (before S44
// called ill-formed, any reference member bound to a temporary in the operand counting, a bug)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
const M& id(const M& x) { return x; }
M gm{7};
T0 f() { return T0{id(gm)}; }
T0 h() { return T0{id(T0{gm}.m)}; }
T0 k() { putchar('k'); return {id(T0{M{1}}.m)}; }
int main() { k(); putchar('|'); return f().m.v + h().m.v - 14; }
