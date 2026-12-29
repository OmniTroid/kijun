// expect: exit 5
// [basic.start.static]/2, [expr.const.init]/6: a namespace-scope reference initialized by a call of a constexpr function
// returning a reference to an object with static storage duration is constant-initialized, so an earlier dynamic
// initialization reads through it (S53; before, dynamic initialization: undefined behavior, [basic.life]/3)
int f();
int y = f();
constexpr int g = 5;
constexpr const int& get() { return g; }
const int& r = get();
int f() { return r; }
int main() { return y; }
