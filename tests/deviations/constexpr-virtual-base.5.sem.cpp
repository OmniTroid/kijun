// expect: exit 7
// [basic.types.general]/9, [class.default.ctor]/4, [expr.const.core]/2: a constexpr variable of a class with a virtual base
// class initialized by implicitly defined constructors, its member of the virtual base class read in a constant expression
// through a base class (S56 fixed the path through the place of the virtual base class, which read 0)
struct V { int v = 7; };
struct L : virtual V { };
struct R : virtual V { };
struct D : L, R { int d = 3; };
constexpr D dd;
static_assert(dd.v == 7);
static_assert(static_cast<const L&>(dd).v == 7);
int main() { return dd.v; }
