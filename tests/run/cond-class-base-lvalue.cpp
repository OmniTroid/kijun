// expect: exit 15
// [expr.cond]/4.1: of an lvalue of D and an lvalue of its base B, only `D` converts to "lvalue
// reference to B", binding directly; the result is an lvalue of B (/5) designating the base class
// subobject or the B object, so it can be assigned.
struct B { int v; };
struct D : B { int w; };
int argc = 1;
int main() {
  D d{{1}, 2};
  B b{4};
  (argc > 0 ? d : b).v = 10;
  (argc > 5 ? d : b).v += 1;
  return d.v + b.v;
}
