// expect: exit 0
// [basic.start.term]/3, [stmt.dcl]/4: a constructed block variable with static storage duration with constant destruction is
// destroyed after every other object with static storage duration, though it was constructed after r.
struct D { int v; constexpr ~D() { v = 0; } };
D* f() { static D s{5}; return &s; }
struct R { ~R() { if (f()->v != 5) throw 0; } };
R r;
int main() { return f()->v - 5; }
