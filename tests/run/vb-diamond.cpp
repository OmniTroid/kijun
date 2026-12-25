// expect: exit 112
// [class.mi]/4, /6: one V subobject shared by A and B in a D; d.v is unambiguous
// ([class.member.lookup]/5, /8) and the V reached through A and through B is one object, whose
// addresses compare equal ([expr.eq]/3); [class.base.init]/15: V first, then A, B, the members, the
// body; [class.dtor]/13: the reverse, V last
extern "C" int putchar(int);
struct V { int v = 7; V() { putchar('V'); } ~V() { putchar('v'); } };
struct A : virtual V { int a = 1; A() { putchar('A'); } ~A() { putchar('a'); } };
struct B : virtual V { int b = 2; B() { putchar('B'); } ~B() { putchar('b'); } };
struct D : A, B { int d = 3; D() { putchar('D'); } ~D() { putchar('d'); } };
int main() {
  int r;
  {
    D d;
    d.v = 5;
    V* p1 = static_cast<A*>(&d);
    V* p2 = static_cast<B*>(&d);
    r = (p1 == p2) + d.v + d.a + d.b + d.d + (sizeof(D) == 40) * 100;
  }
  putchar('\n');
  return r;
}
