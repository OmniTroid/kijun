// expect: exit 21
// [class.temporary]/6: a dynamic_cast to a derived class of a temporary expression refers to its complete object,
// which lives as long as the reference
int t = 0;
struct B { virtual ~B() { t = t * 10 + 1; } };
struct D : B { ~D() { t = t * 10 + 2; } };
int main() {
  int x;
  { const D& r = dynamic_cast<const D&>(static_cast<const B&>(D{})); x = t; (void)r; }
  return x * 100 + t;
}
