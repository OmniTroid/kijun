// expect: exit 15
// [conv.mem]/2: `int A::*` converted through B and through C to `int D::*`, for `D : B, C` with both
// derived from A, refers to the member in the B side's and in the C side's instance of A: different
// subobjects, by address, which compare unequal ([expr.eq]/5); each equals the pointer to member of D's
// own designation of it ([expr.unary.op]/3: `&B::a` has type `int A::*`)
struct A { int a; };
struct B : A { int b; };
struct C : A { int c; };
struct D : B, C { int d; };
int main() {
  int B::* pb = &A::a;
  int C::* pc = &A::a;
  int D::* db = pb;
  int D::* dc = pc;
  D d{};
  d.B::a = 1;
  d.C::a = 2;
  return (&(d.*db) == &d.B::a) + (&(d.*dc) == &d.C::a) * 2 + (db != dc) * 4 + (d.*db + d.*dc == 3) * 8;
}
