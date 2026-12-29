// expect: exit 12
// [class.virtual]/9, [dcl.constexpr]/4, [expr.const.core]/2: a virtual call whose final overrider has a covariant return
// type converted to the base class subobject Y at a nonzero offset, its result stored in a local, in a constant
// evaluation (S56)
struct X { int a = 1; };
struct Y { int b = 2; };
struct A { constexpr virtual const Y* get() const { return nullptr; } };
struct D : X, Y, A { constexpr const D* get() const override { return this; } };
constexpr int f() { D d; const A& r = d; const Y* p = r.get(); return (p == static_cast<const Y*>(&d)) * 10 + p->b; }
static_assert(f() == 12);
int main() { return f(); }
