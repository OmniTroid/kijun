// expect: exit 7
// [basic.start.static]/2: `(int*)&c` is a const_cast ([expr.cast]/4), a constant expression, so `g` is
// constant-initialized before the dynamic initialization of `a`
int f();
int a = f();
const int c = 7;
int* g = (int*)&c;
int f() { return g ? *g : 9; }
int main() { return a; }
