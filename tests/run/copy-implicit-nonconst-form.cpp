// expect: exit 0
// [class.copy.ctor]/7: a member whose only copy constructor takes `M&` gives the implicitly
// declared copy constructor of its class the form `X(X&)`, which copies a non-const lvalue (and
// so does a class derived from X, whose base class subobject is such a subobject).
extern "C" int putchar(int);
struct M {
  M() {}
  M(M&) { putchar('n'); }
};
struct X { M m; };
struct Y : X { int k = 1; };
int main() {
  X a;
  X b(a);
  Y c;
  Y d(c);
  putchar('\n');
  return d.k - 1;
}
