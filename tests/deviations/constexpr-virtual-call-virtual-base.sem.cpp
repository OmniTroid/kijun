// expect: exit 6
// [dcl.constexpr]/4, [class.virtual]/2, [expr.const.core]/2: virtual calls in constant evaluations through the virtual base
// class subobject V (and through L) of a D whose final overrider is R's, as at run time (S56)
struct V { int v = 5; constexpr virtual int get() const { return v; } };
struct L : virtual V { };
struct R : virtual V { constexpr int get() const override { return v + 1; } };
struct D : L, R { };
constexpr int f() { D d; const V& r = d; return r.get(); }
static_assert(f() == 6);
constexpr int h() { D d; const L& l = d; return l.get(); }
static_assert(h() == 6);
int main() { return f(); }
