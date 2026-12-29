// expect: exit 0
// [basic.start.term]/3, /4, [stmt.dcl]/3, [expr.const.defns]/3: d is first initialized during a's destruction; when its
// initialization completes it is found to have constant destruction (S59, MODEL.md 9.2's S59 [I]: decided then, as S58
// decides it at the start of termination for the others), so it is destroyed after every other object with static storage
// duration: r's destructor, run after a's, finds d.v still 5 (a binary that destroys d when a's destruction completes, in
// /4's order applied to the objects not yet destroyed, finds 0 and throws from a destructor: std::terminate).
struct D { int v; constexpr ~D() { v = 0; } };
const D* p = nullptr;
struct R { ~R() { if (p && p->v != 5) throw 0; } };
struct A { ~A() { static D d{5}; p = &d; } };
R r;
A a;
int main() { return 0; }
