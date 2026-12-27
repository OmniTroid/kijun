// expect: exit 5
// [basic.start.static]/2: `const_cast<int*>(&c)` is a constant expression, so `g` is constant-initialized and the
// dynamic initialization of `a`, before it in the order of definitions, reads its value
const int c = 5;
int f();
int a = f();
int* g = const_cast<int*>(&c);
int f() { return g ? *g : 9; }
int main() { return a; }
