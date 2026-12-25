// expect: exit 63
// [conv.mem]/2 over two levels, C : B : A: `int A::*` converts to `int C::*` directly and through
// `int B::*`, both referring to the member in C's instance of A ([expr.eq]/5: they compare equal);
// a qualification conversion may follow ([conv.qual])
struct A { int a; int b; };
struct B : A { int c; };
struct C : B { int d; };
int main() {
  int C::* p = &A::b;
  int B::* q = &A::b;
  int C::* r = q;
  const int C::* s = &A::a;
  C c{};
  c.*p = 3;
  return (p == r) + (r == &C::b) * 2 + (p != &A::a) * 4 + (c.b == 3) * 8 + (c.*s == 0) * 16 + (s == &C::a) * 32;
}
