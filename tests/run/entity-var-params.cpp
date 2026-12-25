// expect: exit 42
// Parameters are variables of their function's definition ([basic.pre]/7): one named differently
// in a declaration and the definition is named by the definition's name ([dcl.fct]/20, note), and
// an unnamed one is still initialized by its argument. The implicitly defined copy constructor and
// copy assignment operator of H, not trivial since M's are user-provided, copy from their parameter
// ([class.copy.ctor]/15, [class.copy.assign]/12).
extern "C" int putchar(int);
int sub(int x, int y);
int sub(int y, int x) { return y - x; }
int second(int, int b) { return b; }
struct M {
  char c;
  M(char x) : c(x) {}
  M(const M& o) : c(o.c) { putchar('C'); }
  M& operator=(const M& o) {
    c = o.c;
    putchar('A');
    return *this;
  }
};
struct H {
  M m;
  int k;
  int take(H, int n) const { return n + k; }
};
int main() {
  H h{M('x'), 4};
  H h2 = h;
  H h3{M('y'), 6};
  h2 = h3;
  putchar(h2.m.c);
  int t = h.take(h3, 10);
  putchar('\n');
  return sub(5, 2) + second(1, 20) + t + h2.k - 1;
}
