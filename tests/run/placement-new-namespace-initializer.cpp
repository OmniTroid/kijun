// expect: exit 5
// [basic.start.static]/2, [expr.const.core]/2.20: a placement new-expression into g, whose storage did not begin within the
// evaluation, is no constant expression, so p is dynamically initialized, after g's constant initialization
#include <new>
int g = 1;
int* p = new (&g) int(4);
int main() { return g + (p == &g); }
