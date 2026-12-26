// expect: exit 0
// [namespace.udecl]/11, [basic.scope.scope]/3, /4: B::operator=(int) considered as a member of D has the
// object parameter D&, which corresponds to D::operator=(int)'s, so it is hidden; B::operator=(long) const
// has const D&, which does not correspond to D::operator=(long)'s D&, so both are candidates and the
// object decides ([over.ics.rank]/3.2.6)
struct B {
  int v = 0;
  B& operator=(int x) { v = x; return *this; }
  const B& operator=(long) const { return *this; }
};
struct D : B {
  using B::operator=;
  D& operator=(int x) { v = 100 + x; return *this; }
  D& operator=(long x) { v = 200 + (int)x; return *this; }
};
int main() {
  D d;
  d = 1;
  if (d.v != 101) return 1;
  d = 2L;
  if (d.v != 202) return 2;
  const D& c = d;
  c = 3L;
  if (d.v != 202) return 3;
  return 0;
}
