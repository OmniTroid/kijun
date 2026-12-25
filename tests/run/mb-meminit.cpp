// expect: exit 0
// [class.base.init]/2, /3: a mem-initializer-id names a direct base class, also one that is an
// indirect base as well ([class.mi]/3, note); /15: the direct base classes in declaration order
extern "C" int putchar(int);
struct A { int v; A(int x) : v(x) { putchar('0' + x); } };
struct B : A { B() : A(2) { putchar('b'); } };
struct D : A, B { D() : B(), A(1) { putchar('d'); } int sum() { return B::v * 10; } };
int main() {
  D d;
  putchar('\n');
  return d.sum() + static_cast<A&>(static_cast<B&>(d)).v - 22;
}
