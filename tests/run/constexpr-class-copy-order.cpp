// expect: exit 6
// [basic.start.static]/2, [class.copy.ctor]/12, /13, /15, [expr.const.core]/2: a copy by a trivial copy constructor
// of a constexpr object, and of a member of a class temporary created within the initializer, is a constant
// expression, so both are constant initializations, before the dynamic initialization of `y` (S48; before S48 dynamic,
// and f returned 0)
struct M { int a; int b; };
struct N { M m; int c; };
constexpr M cm{1, 2};
int f();
int y = f();
M m = cm;
M n = N{{3, 4}, 5}.m;
int f() { return m.b + n.b; }
int main() { return y; }
