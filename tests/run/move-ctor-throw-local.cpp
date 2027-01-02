// expect: exit 0
// [expr.prim.id.unqual]/15, [except.throw]/2 (S91, a bug since S54): the operand of a throw-expression that is an
// id-expression naming a local or a parameter is move-eligible, an xvalue, so the exception object is initialized by the
// move constructor, unless the block scope of a try-block lies between the variable's declaration and the throw-expression
// (`h`: copied); a handler's variable is movable (`k`)
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(S&& o) : v(o.v) { putchar(77); } };
void f(S p) { throw p; }
void g() { try { S s; throw s; } catch (S&) { putchar(103); } }
void h() { S s; try { throw s; } catch (S&) { putchar(104); } }
void k() { try { throw S(); } catch (S e) { putchar(107); throw e; } }
void m() { S s; { throw s; } }
int main() {
  S a; try { f(a); } catch (S&) { putchar(10); }
  g(); putchar(10); h(); putchar(10);
  try { k(); } catch (S&) { putchar(10); }
  try { m(); } catch (S&) { putchar(10); }
  return 0;
}
