// expect: exit 4
// [class.mem.general], [dcl.init.aggr]/5 (S83): a default member initializer `A a{}` of an aggregate whose member U has a
// user-provided default constructor: u is value-initialized, default-initialized by U() without zero-initialization (S65's mark,
// TExpr.uninit), b copy-initialized from {}, zero. Before S83 the reference's machine stopped on the mark of S65, which the default
// member initializer's use wrapped as an expression ("internal: a step of construction outside an initialization"); the C++ tool
// ran it
struct U { int x; U() { x = 4; } };
struct A { U u; int b; };
struct T { A a{}; };
int main() { T t; return t.a.u.x + t.a.b; }
