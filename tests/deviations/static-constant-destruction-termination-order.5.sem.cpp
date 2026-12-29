// expect: exit 0
// [basic.start.term]/3, [stmt.dcl]/4, [class.temporary]/6: the temporary a block variable of reference type with static
// storage duration that is not constexpr extends (S59), of a class whose user-provided constexpr destructor modifies only it,
// has constant destruction (S58: found at the start of termination), so it is destroyed after r, whose destructor finds d.v
// still 5.
struct D { int v; constexpr ~D() { v = 0; } };
struct R { const D* p = nullptr; ~R() { if (p && p->v != 5) throw 0; } };
R r;
int f() { static const D& d = D{5}; r.p = &d; return d.v; }
int main() { return f() - 5; }
