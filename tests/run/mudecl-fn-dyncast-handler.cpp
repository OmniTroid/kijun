// expect: exit 0
// [namespace.udecl]/12, [expr.dynamic.cast]/9, [except.handle]/3: a function named by a using-declarator
// called through the result of a dynamic_cast and on the object a handler catches
struct B { virtual ~B() { } int f() { return 4; } virtual int v() { return 5; } };
struct D : B { using B::f; using B::v; };
struct E : D { int v() override { return 6; } };
int main() {
  E e;
  B* pb = &e;
  D* pd = dynamic_cast<D*>(pb);
  if (!pd || pd->f() != 4 || pd->v() != 6) return 1;
  try {
    throw D();
  } catch (D& d) {
    if (d.f() != 4 || d.v() != 5) return 2;
  }
  return 0;
}
