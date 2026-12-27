// expect: exit 4
// [expr.cast]/4: const int D::* to int B::* is static_cast<const int B::*> ([expr.static.cast]/11) followed by a
// const_cast
struct B { int b; };
struct D : B {};
int main() {
  const int D::* p = &D::b;
  int B::* q = (int B::*)p;
  B x{4};
  return x.*q;
}
