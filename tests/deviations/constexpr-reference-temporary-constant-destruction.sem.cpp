// expect: exit 5
// [dcl.constexpr]/6, [expr.const.defns]/3: the temporary a constexpr reference binds, of a class with a user-provided
// constexpr destructor that modifies only the temporary, has constant destruction, so the reference is well-formed (S55),
// and the temporary is destroyed at termination after every other object with static storage duration
// ([basic.start.term]/3, S57)
struct D { int v; constexpr ~D() { v = 0; } };
constexpr const D& rd = D{5};
int main() { return rd.v; }
