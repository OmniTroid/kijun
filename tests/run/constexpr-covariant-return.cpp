// expect: exit 12
// [class.virtual]/9, [expr.const.core]/2: a virtual call whose final overrider has a covariant return type, its result
// converted to the return type of the function selected (to a base class subobject at offset 0; with an adjustment, and
// stored in a local, catalogue `constexpr-covariant-return-adjustment`), in a constant evaluation
struct A { int b = 2; constexpr virtual const A* get() const { return nullptr; } };
struct D : A { constexpr const D* get() const override { return this; } };
constexpr int f() { D d; const A& r = d; return (r.get() == &d) * 10 + r.get()->b; }
static_assert(f() == 12);
int main() { return f(); }
