// expect: exit 0
// [namespace.udecl]/11, [class.virtual]/2: D::f(int) overrides B::f(int) by its own declaration and hides
// it from the set using B::f names; through a B& the final overrider D::f(int) runs; B::f(char), named, is
// called virtually by d.f('a'); a qualified call is non-virtual ([class.virtual]/16)
struct B {
  virtual int f(int) { return 1; }
  virtual int f(char) { return 2; }
};
struct D : B {
  using B::f;
  int f(int) override { return 3; }
};
struct E : D {
  int f(char) override { return 4; }
};
int main() {
  D d;
  B& b = d;
  if (b.f(0) != 3 || d.f(0) != 3 || d.f('a') != 2 || d.B::f(0) != 1) return 1;
  E e;
  D& r = e;
  if (r.f('a') != 4 || r.D::f('a') != 2 || r.f(0) != 3) return 2;
  return 0;
}
