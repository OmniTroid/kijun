// expect: exit 0
// [dcl.init.ref]/5: a reference to a base class binds to the base class subobject of an lvalue of
// a derived class, and a reference to const to that of a temporary materialized from a prvalue,
// which then lives as long as the reference ([class.temporary]/6); [expr.static.cast]/2, /4
extern "C" int putchar(int);
struct B { int v; B(int x) : v(x) {} ~B() { putchar('b'); } };
struct D : B { int w; D(int x) : B(x), w(x + 1) {} ~D() { putchar('d'); } };
int get(const B& b) { return b.v; }
D make(int x) { return D(x); }
int main() {
  D d(5);
  B& rb = d;
  rb.v = 6;
  if (d.v != 6 || get(d) != 6) return 1;
  const B& rc = d;
  if (&rc != &rb) return 2;
  {
    const B& rt = make(7);         // binds to the base of the temporary D, extended
    putchar('|');
    if (rt.v != 7) return 3;
  }                                // the D is destroyed here: d b
  putchar('|');
  if (get(make(8)) != 8) return 4; // the temporary lives to the end of the full-expression: d b
  putchar('|');
  D& back = static_cast<D&>(rb);
  if (&back != &d || back.w != 6) return 5;
  B& up = static_cast<B&>(d);
  const D& cd = static_cast<const D&>(rc);
  if (&up != &rb || cd.w != 6) return 6;
  putchar('\n');
  return 0;
}
