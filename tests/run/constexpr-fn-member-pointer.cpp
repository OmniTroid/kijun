// expect: exit 7
// [expr.const.core]/2: pointers to data members as parameters and results of constexpr functions (S53)
struct S { int a; int b; };
constexpr S s = {3, 4};
constexpr int S::* pick(bool first) { return first ? &S::a : &S::b; }
constexpr int get(const S& x, int S::* m) { return x.*m; }
static_assert(get(s, pick(true)) == 3 && get(s, pick(false)) == 4);
constexpr int S::* m = pick(false);
static_assert(s.*m == 4);
int main() { return get(s, pick(true)) + s.*m; }
