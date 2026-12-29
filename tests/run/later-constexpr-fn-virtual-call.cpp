// expect: not in the reference yet
// [expr.const.core]/2: a virtual call whose possible targets include a constexpr function (MODEL.md 9.2 [I]); S52: the constant mode stops at the member call (slices 3 and 4)
struct A { constexpr virtual int f() const { return 1; } };
constexpr A a;
static_assert(a.f() == 1);
int main() { return 0; }
