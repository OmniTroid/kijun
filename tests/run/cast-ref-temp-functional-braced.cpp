// expect: exit 5
// [expr.type.conv]/2, [dcl.init.list]/3.10: CS{2} for `typedef const S& CS;` direct-initializes an invented reference
// from a braced-init-list: a prvalue S copy-list-initialized and bound, destroyed at the end of the full-expression
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
typedef const S& CS;
int f(const S& s) { return s.v; }
int main() {
  int x = f(CS{2});
  x += CS{3}.v;
  putchar('|');
  CS{4};
  putchar('\n');
  return x;
}
