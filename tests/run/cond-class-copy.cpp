// expect: exit 13
// [expr.cond]/7: a prvalue result of class type is copy-initialized from the operand evaluated; for
// the lvalue `l` that runs A's copy constructor ([dcl.init.general]/16.6.2.1), for the prvalue A(1)
// none ([dcl.init.general]/16.6.1).
extern "C" int putchar(int);
struct A {
  int v;
  A(int x) : v(x) {}
  A(const A& o) : v(o.v + 10) { putchar('c'); }
};
int k = 0;
int main() {
  A l(3);
  A r = k ? A(1) : l;
  putchar('\n');
  return r.v;
}
