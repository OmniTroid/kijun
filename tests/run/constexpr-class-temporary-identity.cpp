// expect: exit 0
// [intro.object]/9, [expr.eq]/4, [expr.const.core]/2: two temporaries are two objects, and a temporary is not a
// variable, whatever their values
struct S { int v; };
int g;
static_assert(&static_cast<const S&>(S{1}) != &static_cast<const S&>(S{1}));
static_assert(!(&static_cast<const S&>(S{1}).v == &static_cast<const S&>(S{1}).v));
static_assert(&static_cast<const S&>(S{1}).v != &g);
static_assert(&static_cast<const S&>(S{1}).v != nullptr);
int main() { return 0; }
