// expect: exit 3
// [basic.start.static]/2 (S63): `int x = g();` is constant-initialized, the new-expression's storage deallocated within the
// evaluation of g(), so `y = h()`, a dynamic initialization before it, reads 3
constexpr int g() { int* p = new int(3); int v = *p; delete p; return v; }
int h();
int y = h();
int x = g();
int h() { return x; }
int main() { return y; }
