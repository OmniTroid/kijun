// expect: exit 0
// [basic.start.term]/3, [expr.const.defns]/3: d, not usable in constant expressions, of a class whose user-provided constexpr
// destructor modifies only d, has constant destruction, so it is destroyed after every other object with static storage
// duration: r's destructor, run first by /4 (r was constructed first), finds d.v still 5. A binary that destroys d first, in
// /4's order, finds 0 and throws from a destructor, which calls std::terminate ([except.spec]/8, [except.terminate]).
struct D { int v; constexpr ~D() { v = 0; } };
struct R { ~R(); };
R r;
D d{5};
R::~R() { if (d.v != 5) throw 0; }
int main() { return 0; }
