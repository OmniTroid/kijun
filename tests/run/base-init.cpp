// expect: exit 0
// [class.base.init]/2, /3, /7, /13: a mem-initializer names the direct base class by its name, a
// typedef-name or a qualified name; the base class subobject is initialized first, then the
// members in declaration order whatever the order of the mem-initializers, then the body runs;
// destruction is in the reverse order ([class.dtor]/13)
extern "C" int putchar(int);
struct M { char c; M(char x) : c(x) { putchar(c); } ~M() { putchar(c - 32); } };
struct A { int a; A(int v) : a(v) { putchar('0' + v); } A() : a(7) { putchar('d'); } ~A() { putchar('~'); } };
typedef A AA;
struct B : A {
  M m1, m2;
  B() : m2('y'), A(3), m1('x') { putchar('|'); }
  B(int v) : AA(v), m1('p'), m2('q') { putchar('|'); }
  B(int v, int w) : B(v + w) { putchar('!'); }   // delegating
  ~B() { putchar('/'); }
};
struct Outer { struct In { int i; In(int v) : i(v) {} }; };
struct C : Outer::In { C() : Outer::In(9) {} };
struct Agg { int x, y; };
struct D : Agg { D() : Agg{1, 2} {} D(int) : Agg() {} };
struct E : A { M m{'e'}; };                    // the implicit default constructor: A() first
int main() {
  { B b; putchar('\n'); }
  putchar('\n');
  { B b(4); putchar('\n'); }
  putchar('\n');
  { B b(2, 3); putchar('\n'); }
  putchar('\n');
  { E e; putchar('\n'); }
  putchar('\n');
  C c;
  D d, z(0);
  return c.i + d.x + d.y + z.x + z.y - 12;
}
