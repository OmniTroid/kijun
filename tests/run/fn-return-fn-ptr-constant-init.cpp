// expect: exit 1
// [basic.start.static]/2, [expr.const.core] (S93): a namespace-scope pointer to function initialized by a call of a
// constexpr function returning one is constant-initialized, so a dynamic initializer before it reads its value
int g(int x) { return x + 1; }
constexpr int (*h())(int) { return g; }
int f();
int y = f();
int (*p)(int) = h();
int f() { return p == g; }
int main() { return y; }
