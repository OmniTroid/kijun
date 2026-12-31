// expect: undefined
// [class.cdtor]/6 (S75): in B's constructor the operand refers to the object under construction (the D object whose B
// subobject is being constructed, S22's [I]) and its static type is a pointer to D, not to B or one of its bases; the cast is
// to D itself ([expr.dynamic.cast]/3)
struct D;
struct B { B(D* d); int b = 0; };
struct D : B { D() : B(this) {} int v = 0; };
D* seen;
B::B(D* d) { seen = dynamic_cast<D*>(d); }
int main() {
  D d;
  return seen == &d ? 0 : 1;
}
