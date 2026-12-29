// expect: exit 5
// [expr.const.core]/2.2: control passes through the declarations of block variables of reference type with static storage
// duration usable in constant expressions (constant-initialized, [expr.const.init]/7), and their reads are constant
int g = 2;
constexpr int f() { static const int& r = 4; static int& s = g; return r + (&s == &g); }
static_assert(f() == 5);
int main() { return f(); }
