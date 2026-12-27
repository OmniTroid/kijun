// expect: exit 21
// [basic.start.static]/2: the constant-initialized static variable before any dynamic initialization
int f();
int x = f();
static int y = 20;
int f() { return y + 1; }
int main() { return x; }
