// expect: ill-formed
// [expr.const.core]/2, [basic.compound]/6: an indirection through a pointer to a local of a function whose call has
// ended has undefined behavior
constexpr int* leak() { int x = 1; return &x; }
constexpr int f() { return *leak(); }
static_assert(f() == 1);
int main() { return 0; }
