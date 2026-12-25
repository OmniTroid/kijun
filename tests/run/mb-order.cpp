// expect: exit 0
// [class.base.init]/15: the direct base classes are initialized in declaration order, whatever the
// order of the mem-initializers, then the members; [class.dtor]/13: destroyed in the reverse order;
// [class.mi]/1: any number of direct base classes, each with its own access
extern "C" int putchar(int);
struct A { A() { putchar('a'); } ~A() { putchar('A'); } };
struct B { int b; B(int v) : b(v) { putchar('b'); } ~B() { putchar('B'); } };
struct C { C() { putchar('c'); } ~C() { putchar('C'); } };
struct M { M() { putchar('m'); } ~M() { putchar('M'); } };
class D : public A, B, protected C {
  M m;
public:
  D() : m(), C(), B(4) { putchar('|'); }
  ~D() { putchar('/'); }
  int get() { return b; }
};
struct E : B, A { E() : B(1) {} };   // the implicit destructor
int main() {
  { D d; putchar('\n'); if (d.get() != 4) return 1; }
  putchar('\n');
  { E e; putchar('\n'); }
  putchar('\n');
  return 0;
}
