// expect: exit 0
// [class.member.lookup]/3, /5: x is declared differently in B1 and B2, so the merge of their lookup
// sets would be invalid; the using-declarator in D makes the search in D's scope find B1::x
struct B1 { int x = 1; };
struct B2 { int x = 2; };
struct D : B1, B2 {
  using B1::x;
};
int main() {
  D d;
  if (d.x != 1) return 1;
  d.x = 3;
  return d.B1::x == 3 && d.B2::x == 2 ? 0 : 2;
}
