// expect: exit 0
// [basic.start.term]/3: a static data member with constant destruction is destroyed after every other object with static
// storage duration.
struct D { int v; constexpr ~D() { v = 0; } };
struct S { static D m; };
struct R { ~R(); };
R r;
D S::m{5};
R::~R() { if (S::m.v != 5) throw 0; }
int main() { return 0; }
