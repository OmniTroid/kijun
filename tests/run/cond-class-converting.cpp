// expect: exit 12
// [expr.cond]/4.3.3: of an operand of class A and one of type int, the int converts to A by the
// converting constructor A(int) (a user-defined conversion sequence) and A converts to no int, so the
// result is a prvalue of A (/6, /7).
struct A { int v; A(int x) : v(x + 1) {} };
int argc = 1;
int main() {
  A a(4);
  return (argc > 0 ? 6 : a).v + (argc > 5 ? 9 : a).v;
}
