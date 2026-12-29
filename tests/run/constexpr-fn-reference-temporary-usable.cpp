// expect: exit 7
// [expr.const.init]/6, /7, [class.temporary]/6: a reference at namespace scope (potentially-constant), bound to a
// temporary its initializer, a call of a constexpr function, materializes, is constant-initialized and usable in constant
// expressions; so is the temporary, of a const-qualified type ([expr.const.init]/8)
constexpr int f() { return 4; }
const int& r = f();
static_assert(r == 4);
const int& q = f() - 1;
static_assert(q == 3);
int main() { return r + q; }
