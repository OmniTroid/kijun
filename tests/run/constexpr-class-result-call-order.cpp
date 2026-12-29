// expect: exit 0
// [basic.start.static]/2: the same for a variable initialized by a call of a constexpr function returning an object of
// class type (S55; before, dynamic initialization)
struct P { int a, b; };
constexpr P mk(int x) { return P{x, x + 1}; }
int f();
int y = f();
P p = mk(2);
int f() { return p.b; }
int main() { return y == 3 ? 0 : 1; }
