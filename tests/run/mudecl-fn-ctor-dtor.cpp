// expect: exit 0
// [class.cdtor]/4, [namespace.udecl]/12: a virtual function named by D's using-declarator called from D's
// constructor and destructor runs the final overrider in D, B::v, not E's; outside them, E's
int out = 0;
struct B { virtual int v() { return 1; } virtual ~B() { } };
struct D : B {
  using B::v;
  D() { out += v(); }
  ~D() { out += 10 * this->v(); }
};
struct E : D { int v() override { return 2; } };
int main() {
  {
    E e;
    if (e.v() != 2) return 1;
    D& r = e;
    if (r.v() != 2 || r.D::v() != 1) return 2;
  }
  return out == 11 ? 0 : 3;
}
