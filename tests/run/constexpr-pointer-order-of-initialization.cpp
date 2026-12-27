// expect: exit 3
// [basic.start.static]/2: an initializer that reads a constexpr pointer or a constexpr integer is a constant
// expression, so the initialization is constant initialization, which happens before any dynamic initialization
// (f() sees X::q and X::k initialized)
int g;
constexpr int* p = &g;
struct X { static int* q; static int k; };
int f() { return (X::q == &g) + 2 * (X::k == 3); }
int r = f();
constexpr int c = 3;
int* X::q = p;
int X::k = c;
int main() { return r; }
