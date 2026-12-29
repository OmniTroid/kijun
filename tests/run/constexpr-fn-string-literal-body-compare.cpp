// expect: exit 0
// [expr.const.core]/2, [basic.compound]/4: a pointer value from outside the evaluation (`p`, an evaluation of "foo") and
// the evaluation of another string-literal in the body: they could not be one object with both at one offset, so the
// comparison is that of two objects
constexpr bool isBar(const char* a) { return a == "bar"; }
constexpr const char* p = "foo";
static_assert(!isBar(p));
int main() { return isBar(p); }
