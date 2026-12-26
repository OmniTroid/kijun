// expect: exit 0
// [namespace.udecl]/3: a using-declarator names a member of a virtual base class A; the member is
// that of the one A subobject ([class.mi]/6)
struct A { int a = 1; };
struct B : virtual A { int a = 2; };
struct C : virtual A { };
struct D : B, C {
  using A::a;
};
int main() {
  D d;
  if (d.a != 1) return 1;
  d.a = 7;
  return d.C::a == 7 && d.B::a == 2 ? 0 : 2;
}
