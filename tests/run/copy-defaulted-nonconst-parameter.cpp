// expect: exit 0
// [class.copy.ctor]/15: a defaulted copy constructor copies each member from the corresponding
// member of its parameter: `X(X&) = default` from a non-const lvalue, which selects M(M&), and
// `X(const X&) = default` from a const one, which selects M(const M&). Each is a function of its
// own ([basic.link]/8), with a definition of its own.
extern "C" int putchar(int);
struct M {
  M() {}
  M(const M&) { putchar('c'); }
  M(M&) { putchar('n'); }
};
struct X {
  M m;
  X() {}
  X(const X&) = default;
  X(X&) = default;
};
int main() {
  X a;
  X b(a);
  const X c;
  X d(c);
  putchar('\n');
  return 0;
}
