// expect: exit 0
// [class.temporary]/6, [expr.const.init]/1, [basic.start.static]/2: a reference with static storage duration bound to the
// temporary a call returning an object of class type initializes, the temporary's initializer folded as its values
// (Env.foldExtends; S54 stopped at a class temporary initialized by a call): constant-initialized, before the earlier
// dynamic initialization of `y`, which reads it
struct P { int a, b; };
constexpr P mk(int x) { return P{x, x + 1}; }
int f();
int y = f();
constexpr const P& r = mk(1);
int f() { return r.b; }
int main() { return y == 2 ? 0 : 1; }
