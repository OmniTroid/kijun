// expect: exit 4
// [expr.cast]/4: a static_cast followed by a const_cast: const B* to D* is static_cast<const D*> ([expr.static.cast]/12),
// then const_cast<D*>; an lvalue of const B to D& likewise ([expr.static.cast]/2)
struct B { int b; };
struct D : B { int d; };
const D dd{{1}, 2};
int main() {
  const B* pcb = &dd;
  D* pd = (D*)pcb;
  const B& cb = dd;
  D& rd = (D&)cb;
  return pd->d + rd.d;
}
