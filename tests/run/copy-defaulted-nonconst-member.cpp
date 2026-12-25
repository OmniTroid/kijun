// expect: exit 0
// [class.copy.ctor]/10: `X(X&) = default` is not deleted when the member is copied from a
// non-const lvalue by M(M&), although M cannot be copied from a const one.
extern "C" int putchar(int);
struct M {
  M() {}
  M(M&) { putchar('n'); }
};
struct X {
  M m;
  X() {}
  X(X&) = default;
};
int main() {
  X a;
  X b(a);
  putchar('\n');
  return 0;
}
