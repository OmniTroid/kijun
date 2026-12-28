// expect: ill-formed
// [expr.const.core]/2, [class.temporary]/4: the destruction of a temporary invokes a constexpr destructor defined after the point
struct S { int v; constexpr ~S(); };
static_assert(S{1}.v == 1);
constexpr S::~S() {}
int main() { return 0; }
