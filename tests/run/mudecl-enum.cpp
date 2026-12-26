// expect: exit 0
// [namespace.udecl]/2 (note), /3: using-declarators in D name the member enumeration B::E, whose
// enumerators they do not bind, an enumerator of it, and the scoped enumeration B::F
struct B {
  enum E { e1, e2 };
  enum class F { f1, f2 };
};
struct D : B {
  using B::E;
  using B::e2;
  using B::F;
  E v = e2;
  F w = F::f2;
};
int main() {
  D d;
  if (d.v != D::e2) return 1;
  D::E x = D::e1;
  if (x != B::e1) return 2;
  D::F y = D::F::f2;
  return y == d.w ? 0 : 3;
}
