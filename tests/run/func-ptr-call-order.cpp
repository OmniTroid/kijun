// expect: exit 0
// [expr.call]/8 (S92): the postfix-expression is sequenced before each expression in the expression-list, under either order
// of the parameters' initializations
extern "C" int putchar(int);
int g(int x, int y) { return x + y; }
using F = int (*)(int, int);
F choose() { putchar('c'); return g; }
int arg(int v) { putchar('a'); return v; }
int main() {
  int r = choose()(arg(1), arg(2));
  putchar('\n');
  return r == 3 ? 0 : 1;
}
