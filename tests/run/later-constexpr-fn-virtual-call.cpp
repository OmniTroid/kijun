// expect: not in the reference yet
// [expr.const.core]/2: a virtual call whose possible targets include a constexpr function (MODEL.md 9.2 [I])
struct A { constexpr virtual int f() const { return 1; } };
constexpr A a;
static_assert(a.f() == 1);
int main() { return 0; }
