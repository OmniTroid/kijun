// expect: exit 0
// [class.temporary]/6: a member of the result of a static_cast to a reference to a derived class of a temporary
// expression: the complete object is extended (S44)
int t = 0;
struct B { int b; ~B() { t = t * 10 + 1; } };
struct D : B { int d; ~D() { t = t * 10 + 2; } };
int main() {
  int x;
  { const int& r = static_cast<const D&>(static_cast<const B&>(D{{1}, 2})).d; x = t; (void)r; }
  return x == 0 && t == 21 ? 0 : 1;
}
