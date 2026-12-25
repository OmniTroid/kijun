// expect: exit 15
// [expr.static.cast]/11 over two levels, C : B : A, and in steps: `int C::*` to `int A::*` directly and
// through `int B::*` give equal values ([expr.eq]/5); an implicit conversion back to `int B::*` refers
// to the member in B's instance of A, applied to the B subobject of a C ([conv.mem]/2)
struct A { int a; };
struct B : A { int b; };
struct C : B { int c; };
int main() {
  int A::* p = static_cast<int A::*>(&C::c);
  int A::* q = static_cast<int A::*>(static_cast<int B::*>(&C::c));
  int B::* r = p;
  C x{};
  B& bx = x;
  bx.*r = 9;
  A& ax = x;
  return (p == q) + (x.c == 9) * 2 + (ax.*q == 9) * 4 + (static_cast<int C::*>(r) == &C::c) * 8;
}
