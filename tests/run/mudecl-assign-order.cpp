// expect: exit 0
// [over.match.oper]/2, [expr.assign]/1: d = f() through B::operator=(int) named by the using-declarator is
// sequenced as the built-in operator, the right operand first, under either order of evaluation
extern "C" int putchar(int);
struct B { int v = 0; B& operator=(int x) { v = x; putchar('='); return *this; } };
struct D : B { using B::operator=; };
D g;
D& left() { putchar('l'); return g; }
int right() { putchar('r'); return 4; }
int main() {
  left() = right();
  putchar('\n');
  return g.v == 4 ? 0 : 1;
}
