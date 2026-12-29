// expect: exit 4
// [expr.const.init]/7, [basic.start.static]/2: a const integer variable that is not constant-initialized is not usable in
// constant expressions, so a constexpr function reading it makes `x`'s initialization dynamic, after `y` reads it (S52)
int g() { return 4; }
const int k = g();
constexpr int f() { return k; }
int h();
int y = h();
int x = f();
int h() { return x; }
int main() { return y + x; }
