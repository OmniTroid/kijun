// expect: exit 0
// [expr.static.cast]/5, [dcl.init.ref]/5.4.1: static_cast<const T&>(S{3}) by T's converting constructor binds to a
// temporary T, which the reference extends; the operand's S is the full-expression's ([class.temporary]/6: "without a
// user-defined conversion" is about a glvalue operand; MODEL.md 14 [I], CWG 2666); static_cast<const U&>(3) the same
// with U's constructor; as an argument the temporary lives until the end of the full-expression
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
struct T { int w; T(const S& s) : w(s.v * 10) {} ~T() { putchar('t'); } };
struct U { int v; U(int x) : v(x) {} ~U() { putchar('u'); } };
int f(const T& t) { return t.w; }
int main() {
  {
    const T& r = static_cast<const T&>(S{3});
    putchar('|');
    if (r.w != 30) return 1;
    const U& q = static_cast<const U&>(4);
    putchar('|');
    if (q.v != 4) return 2;
  }
  putchar('|');
  if (f(static_cast<const T&>(S{5})) != 50) return 3;
  putchar('\n');
  return 0;
}
