// expect: exit 37
// [over.ics.rank]/4.1: the pointer-to-member conversion of `&B::x` to `int D::*` is better than its
// boolean conversion ([conv.bool]), both of Conversion rank; a pointer-to-member conversion may be
// followed by a qualification conversion ([over.ics.scs]/3, [conv.qual]); the identity is better than
// a conversion to `const int D::*` (/3.2.1); the null member pointer value converts to the null member
// pointer value both ways ([conv.mem]/2, [expr.static.cast]/11)
struct B { int x; };
struct D : B { int y; };
struct E : D { int z; };
int f(int D::*) { return 1; }
int f(bool) { return 2; }
int g(const int E::*) { return 4; }
int h(int B::*) { return 8; }
int h(const int D::*) { return 16; }
int main() {
  int D::* n = 0;
  int B::* nb = static_cast<int B::*>(n);
  int E::* ne = nb;
  return f(&B::x) + g(&B::x) + h(&B::x) + (nb == 0) * 32 + (ne == nullptr) * 64 + (static_cast<int B::*>(ne) == 0) * 128 - 200;
}
