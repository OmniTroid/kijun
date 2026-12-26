// expect: exit 0
// [class.member.lookup]/5, /11: the lookup set of i in D has the declaration set {B1::i} and the two B1
// subobjects, so the lookup is unambiguous and &D::i has type int B1::* ([expr.unary.op]/3); only its
// conversion to int D::* would be ambiguous
struct B1 { int i; };
struct I1 : B1 { };
struct I2 : B1 { };
struct D : I1, I2 { };
int main() {
  int B1::* p = &D::i;
  return p == &B1::i ? 0 : 1;
}
