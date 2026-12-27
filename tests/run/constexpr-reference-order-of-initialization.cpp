// expect: exit 7
// [basic.start.static]/2: initializers that read a reference usable in constant expressions are constant
// expressions, so these initializations are constant initialization
int g;
int& r = g;
const int c = 3;
const int& rc = c;
struct X { static int* q; static int k; };
int f() { return (X::q == &g) + 2 * (X::k == 3) + 4; }
int v = f();
int* X::q = &r;
int X::k = rc;
int main() { return v; }
