// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [basic.indet]/2: the erroneous value of an unsigned char that the right operand of a simple
// assignment to an unsigned char produces replaces the left operand's value; that is no
// erroneous behavior, also in the memberwise assignment of a class whose assignment operator
// is not trivial ([class.copy.assign]/12). Reading the result afterwards is.
extern "C" int putchar(int);
struct M { int v; M& operator=(const M& o) { v = o.v; return *this; } };
struct X { M m; unsigned char c; };
int main() {
  unsigned char a, b = 1;
  b = a;
  X x, y;
  x.m.v = 1;
  y = x;
  putchar('k');
  return b;
}
