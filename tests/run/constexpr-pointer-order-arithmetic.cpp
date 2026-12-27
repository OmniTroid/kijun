// expect: exit 3
// [basic.start.static]/2, [expr.add]/4: pointer arithmetic on the address of an object with static storage duration
// is a constant expression, so these are constant initializations
int a[3];
constexpr int* p = a + 1;
struct X { static int* q; static int* e; };
int f() { return (X::q == &a[2]) + 2 * (X::e == a + 3); }
int r = f();
int* X::q = p + 1;
int* X::e = a + 3;
int main() { return r; }
