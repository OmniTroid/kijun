// expect: exit 9
// [class.temporary]/6, [expr.const.init]/1, /2, [dcl.constexpr]/6: a constexpr reference bound to the temporary its
// initializer, a call of a constexpr function returning a prvalue (or an expression of one), materializes and extends:
// the temporary's initializer is the manifestly constant-evaluated part, folded to its value (MODEL.md 9.2 [D]), and the
// temporary, whose lifetime is the reference's, has static storage duration, so it is constexpr-referenceable (S53
// stopped: the result pointed into a temporary a reference extends within the evaluation)
constexpr int f() { return 4; }
constexpr const int& r = f();
constexpr const int& s = f() + 1;
static_assert(r == 4 && s == 5);
int main() { return r + s; }
