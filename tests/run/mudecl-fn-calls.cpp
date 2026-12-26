// expect: exit 0
// [namespace.udecl]/12: a qualified call d.D::f() is non-virtual and calls the named function; calls from
// D's member functions, constructor and destructor; a static member function named; a virtual function
// named by a using-declaration is called virtually by an unqualified call
int out = 0;
struct B {
  int f() { return 1; }
  static int s() { return 5; }
  virtual int v() { return 7; }
  virtual ~B() { }
};
struct D : B {
  using B::f;
  using B::s;
  using B::v;
  D() { out += f(); }
  ~D() { out += 100 * v(); }
  int all() { return f() + s() + v(); }
};
struct E : D { int v() override { return 9; } };
int main() {
  {
    D d;
    if (d.D::f() != 1 || D::s() != 5 || d.all() != 13) return 1;
    E e;
    D& r = e;
    if (r.v() != 9 || r.D::v() != 7) return 2;
  }
  return out == 1 + 1 + 700 + 700 ? 0 : 3;
}
