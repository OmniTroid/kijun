// expect: exit 0
// [class.abstract]/4, [class.virtual]/2: a using-declarator naming the pure virtual B::f declares no
// member function and overrides nothing, so D stays abstract; E's f overrides B::f, and a call through
// D's using-declarator is virtual
struct B { virtual int f() = 0; virtual ~B() { } };
struct D : B { using B::f; int g() { return f() + 1; } };
struct E : D { int f() override { return 3; } };
int main() {
  E e;
  D& r = e;
  if (r.f() != 3 || r.g() != 4) return 1;
  return 0;
}
