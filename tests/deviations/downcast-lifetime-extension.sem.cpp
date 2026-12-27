// expect: exit 0
// [class.temporary]/6, [expr.static.cast]/2: a static_cast to a reference to a derived class refers to the complete
// object of the temporary, which a reference to a base class bound to the result extends (S44)
int t = 0;
struct B { int b; ~B() { t = t * 10 + 1; } };
struct D : B { int d; ~D() { t = t * 10 + 2; } };
int main() {
  int x;
  { const B& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2})); x = t; (void)r; }
  return x == 0 && t == 21 ? 0 : 1;
}
