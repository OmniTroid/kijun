// expect: exit 0
// [except.ctor]/3, [class.inhctor.init]/1: B's constructor throws: the B subobject's initialization is not
// complete, D's second base class C, initialized before it, is destroyed, and the parameter of class type is
// destroyed ([expr.call]/7, [except.ctor]/2)
extern "C" int putchar(int);
struct S { S() { putchar('s'); } S(const S&) { putchar('k'); } ~S() { putchar('~'); } };
struct C { C() { putchar('c'); } ~C() { putchar('C'); } };
struct B { B(S, int x) { putchar('b'); if (x) throw 1; } ~B() { putchar('B'); } };
S mk() { return S(); }
struct M { M() { putchar('m'); } ~M() { putchar('M'); } };
struct D : C, B { using B::B; M m; };
int main() {
  try { D d(mk(), 1); } catch (int) { putchar('h'); }
  putchar('\n');
  return 0;
}
