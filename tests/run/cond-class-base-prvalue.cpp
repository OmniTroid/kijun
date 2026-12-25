// expect: exit 21
// [expr.cond]/4.3.2: with a prvalue operand of D and one of its base B, D converts to the prvalue B
// (copy-initialized from its base class subobject, [dcl.init.general]/16.6.2.1); the other way no
// sequence is formed; the result is a prvalue of B (/6, /7).
extern "C" int putchar(int);
struct B {
  int v;
  B(int x) : v(x) {}
  B(const B& o) : v(o.v + 10) { putchar('c'); }
};
struct D : B { D(int x) : B(x) {} };
B mkb(int x) { return B(x); }
D mkd(int x) { return D(x); }
int argc = 1;
int main() {
  int r = (argc > 0 ? mkd(1) : mkb(2)).v;
  int s = (argc > 5 ? mkd(1) : mkb(10)).v;
  putchar('\n');
  return r + s;
}
