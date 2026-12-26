// expect: exit 0
// [namespace.udecl]/3: using-declarators in D name a nested class, a typedef-name and an alias of the
// base class B; D::N, D::T, D::U and N, T, U in D denote B's types
struct B {
  struct N { int v; };
  typedef int T;
  using U = long;
};
struct D : B {
  using B::N;
  using B::T;
  using B::U;
  T t = 1;
  N n = { 2 };
  U u = 3;
  T sum() { N m = { 4 }; return t + n.v + static_cast<T>(u) + m.v; }
};
int main() {
  D d;
  D::N x = { 5 };
  D::T y = 6;
  B::N z = x;
  if (z.v != 5 || y != 6) return 1;
  return d.sum() == 10 ? 0 : 2;
}
