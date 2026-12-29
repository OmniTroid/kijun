// expect: exit 0
// [dcl.constexpr]/6, [expr.const.defns]/3, [basic.start.term]/3, [stmt.dcl]/4: the temporary a constexpr block variable of
// reference type with static storage duration binds, of a class with a user-provided constexpr destructor that modifies only
// the temporary, has constant destruction (S59); d's is destroyed after every other object with static storage duration, so
// r's destructor, run first, finds d.v still 5 (a binary that destroys it first finds 0 and throws from a destructor:
// std::terminate); e is never constructed and so never destroyed.
struct D { int v; constexpr ~D() { v = 0; } };
struct R { const D* p = nullptr; ~R() { if (p && p->v != 5) throw 0; } };
R r;
int f() { static constexpr const D& d = D{5}; r.p = &d; return d.v; }
int g() { static constexpr const D& e = D{6}; return e.v; }
int main() { return f() - 5; }
