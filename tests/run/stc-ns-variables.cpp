// expect: exit 10
// [basic.link]/3: variables explicitly declared static at namespace scope have internal linkage;
// [basic.start.static]/2, [basic.start.dynamic]/3: their initialization in order with the other globals
int f(int v) { return v; }
static int a = 1;
int b = f(a + 1);
static const int c = 3;
static int d = f(b + 2);
namespace N { static int e = 0; }
int main() { return a + b + c + d + N::e; }
