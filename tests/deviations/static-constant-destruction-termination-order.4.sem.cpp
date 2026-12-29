// expect: exit 0
// [basic.start.term]/3, [class.temporary]/6, /11: the temporary a reference that is not constexpr extends to static storage
// duration, with constant destruction, is destroyed after every other object with static storage duration, not just after
// its reference (/11's ordering is among objects without constant destruction).
struct D { int v; constexpr ~D() { v = 0; } };
struct R { ~R(); };
R r;
const D& t = D{5};
R::~R() { if (t.v != 5) throw 0; }
int main() { return 0; }
