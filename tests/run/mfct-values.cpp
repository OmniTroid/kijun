// expect: exit 63
// Member functions taking and returning the class: in the body the class is complete
// ([dcl.fct.def.general]/2, [class.mem.general]/11); references to members
// ([expr.call]/15); recursion; output from a member function
extern "C" int putchar(int);
struct V {
  int x, y;
  V plus(V o) const { return V{x + o.x, y + o.y}; }
  V scaled(int k) const { V r = *this; r.x *= k; r.y *= k; return r; }
  int& rx() { return x; }
  const int& ry() const { return y; }
  int fact(int n) const { return n <= 1 ? 1 : n * fact(n - 1); }
  void print() const { putchar('0' + x); putchar('0' + y); putchar('\n'); }
};
int main() {
  int r = 0;
  V a = {1, 2}, b = {3, 4};
  V c = a.plus(b);
  if (c.x == 4 && c.y == 6) r += 1;
  if (a.plus(b).scaled(2).y == 12) r += 2;
  a.rx() = 7;
  if (a.x == 7 && &a.rx() == &a.x) r += 4;
  if (b.ry() == 4 && &b.ry() == &b.y) r += 8;
  if (a.fact(5) == 120) r += 16;
  c.print();
  if (sizeof(a.plus(b)) == sizeof(V)) r += 32;   // an unevaluated call
  return r;
}
