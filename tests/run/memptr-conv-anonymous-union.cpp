// expect: exit 15
// [conv.mem]/2 for a member of an anonymous union member of a base class ([class.mem.general]/3): the
// converted pointer selects that member of D's instance of B, beginning no lifetime by `.*`
// ([class.union.general]/5) but reading the active member; two members of one anonymous union compare
// equal ([expr.eq]/5), also as pointers to members of D
struct B { int k; union { int i; int j; }; };
struct D : B { int z; };
int main() {
  int D::* p = &B::i;
  int D::* q = &B::j;
  D d{};
  d.i = 4;
  return (d.*p == 4) + (p == q) * 2 + (p == &D::j) * 4 + (&B::k != p) * 8;
}
