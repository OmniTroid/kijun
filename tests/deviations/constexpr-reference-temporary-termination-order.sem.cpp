// expect: exit 0
// [basic.start.term]/3, [dcl.constexpr]/6: the temporary a constexpr reference binds has constant destruction, so it is
// destroyed after every other object with static storage duration: r's destructor finds rd.v still 5 (S57). A binary that
// destroys the temporary in /4's order, just after its reference, finds 0 and throws from a destructor (std::terminate).
struct D { int v; constexpr ~D() { v = 0; } };
struct R { ~R(); };
R r;
constexpr const D& rd = D{5};
R::~R() { if (rd.v != 5) throw 0; }
int main() { return 0; }
