// expect: exit 0
// [class.default.ctor]/1, [namespace.udecl]/13: D declares a constructor, so it has no implicitly declared default
// constructor, and default-initialization selects the inherited B(); value-initialization default-initializes
// ([dcl.init.general]/9: D has no default constructor of its own)
extern "C" int putchar(int);
struct B { int v; B() : v(5) { putchar('b'); } };
struct D : B { using B::B; D(char) { v = 6; putchar('c'); } };
int main() {
  D d;
  D e = D();
  D f('x');
  putchar('\n');
  return d.v == 5 && e.v == 5 && f.v == 6 ? 0 : 1;
}
