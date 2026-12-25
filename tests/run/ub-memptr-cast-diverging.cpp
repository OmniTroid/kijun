// expect: undefined: a pointer to member cast to a base class that neither contains its member nor is a base class of the class containing it, per subobject [expr.static.cast]/11
// [expr.static.cast]/11 read per subobject (MODEL.md 14 [I]): A::a as a member of D's B side, cast to
// `int C::*` for the other base C of `D : B, C`, both derived from A: C's own A::a is a member of
// another subobject (Clang's constant evaluation agrees; the Itanium code, and GCC's constant
// evaluation, select the B side's member when applied to the C subobject of a D)
struct A { int a; };
struct B : A { int b; };
struct C : A { int c; };
struct D : B, C { int d; };
int main() {
  int D::* pd = static_cast<int B::*>(&A::a);
  int C::* pc = static_cast<int C::*>(pd);
  return pc != 0;
}
