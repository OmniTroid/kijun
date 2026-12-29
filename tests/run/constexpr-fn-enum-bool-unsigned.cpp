// expect: exit 1
// [expr.const.core]/2: results of enumeration, bool and unsigned types, unsigned arithmetic wrapping ([basic.fundamental]/2)
// and the conversion to unsigned char ([conv.integral]/3) in a constant evaluation, and a case label (S52)
enum class C { x = 3, y = 5 };
constexpr C pick(bool b) { return b ? C::y : C::x; }
constexpr bool isy(C c) { return c == C::y; }
static_assert(isy(pick(true)) && !isy(pick(false)));
static_assert(static_cast<int>(pick(true)) == 5);
constexpr bool even(unsigned n) { return n % 2 == 0; }
static_assert(even(4) && !even(7));
constexpr unsigned char wrap(unsigned char c) { return c + 1; }
static_assert(wrap(255) == 0);
constexpr unsigned u(unsigned a) { return a - 1u; }
static_assert(u(0) == 4294967295u);
int main() { switch (5) { case static_cast<int>(pick(true)): return even(10); default: return 2; } }
