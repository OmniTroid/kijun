// expect: exit 0
// [class.temporary]/6: `*static_cast<const D*>(&x)` is not one of the forms (`*` and `&`), so the D temporary is
// destroyed at the end of the full-expression; the reference is not read (S44)
int t = 0;
struct B { int b; ~B() { t = t * 10 + 1; } };
struct D : B { int d; ~D() { t = t * 10 + 2; } };
int main() {
  int x;
  { const D& r = *static_cast<const D*>(&static_cast<const B&>(D{{1}, 2})); x = t; }
  return x == 21 ? 0 : 1;
}
