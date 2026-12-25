// expect: exit 20
// [over.ics.rank]/4.5: if B is derived from A and C from B, the conversion of `A::*` to `B::*` is
// better than that of `A::*` to `C::*` (both pointer-to-member conversions of Conversion rank,
// [over.ics.scs]/3); the identity is better than a conversion (/3.2.1). The bullet comparing `B::*` to
// `C::*` with `A::*` to `C::*` compares different sources, which only the second standard conversion
// sequences of conversion functions have, none in the subset.
struct A { int a; };
struct B : A { int b; };
struct C : B { int c; };
int f(int B::*) { return 1; }
int f(int C::*) { return 2; }
int g(int C::*) { return 10; }
int g(long) { return 20; }
int main() {
  int A::* pa = &A::a;
  int B::* pb = &B::b;
  return f(pa) + f(pb) * 0 + g(pa) + (f(&C::c) == 2) * 9;
}
