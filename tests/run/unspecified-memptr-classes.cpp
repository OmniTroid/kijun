// expect: unspecified: comparison of pointers to members of two classes neither of which is a base class of the other [expr.eq]/5
// [expr.eq]/5, the first example: `bx` refers to a member of B and `cx` to a member of C, neither a
// base class of the other
struct A {};
struct B : A { int x; };
struct C : A { int x; };
typedef int A::* PA;
int main() {
  int A::* bx = (PA)&B::x;
  int A::* cx = (PA)&C::x;
  bool b1 = (bx == cx);   // unspecified
  return b1;
}
