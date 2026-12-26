// expect: exit 0
// [namespace.udecl]/3, [expr.dynamic.cast]: polymorphic classes named through using-declarators
struct B {
  struct P { virtual ~P() { } };
  struct Q : P { int v = 4; };
};
struct D : B { using B::P; using B::Q; };
int main() {
  D::Q q;
  D::P* p = &q;
  D::Q* r = dynamic_cast<D::Q*>(p);
  return r && r->v == 4 ? 0 : 1;
}
