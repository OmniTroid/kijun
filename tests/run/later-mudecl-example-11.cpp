// expect: not in the reference yet
// [namespace.udecl]/11: the example without i and j (explicit object parameters) and D1, D2
// (inheriting constructors): the set named by a using-declarator in D leaves out the base member
// functions that correspond to a function declared in D
struct B {
  virtual int f(int) { return 1; }
  virtual int f(char) { return 2; }
  int g(int) { return 3; }
  int h(int) { return 4; }
};
struct D : B {
  using B::f;
  int f(int) { return 5; }      // OK, D::f(int) overrides B::f(int)
  using B::g;
  int g(char) { return 6; }     // OK
  using B::h;
  int h(int) { return 7; }      // OK, D::h(int) hides B::h(int)
};
int k(D* p) {
  if (p->f(1) != 5) return 1;   // calls D::f(int)
  if (p->f('a') != 2) return 2; // calls B::f(char)
  if (p->g(1) != 3) return 3;   // calls B::g(int)
  if (p->g('a') != 6) return 4; // calls D::g(char)
  if (p->h(1) != 7) return 5;   // calls D::h(int)
  return 0;
}
int main() {
  D d;
  return k(&d);
}
