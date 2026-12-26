// expect: exit 0
// [namespace.unnamed]/1, [class.derived.general], [class.virtual]: classes of an unnamed namespace,
// one derived from another, with a virtual function, used through the implicit using-directive
namespace {
  struct B { virtual int f() { return 1; } int b = 10; };
  struct D : B { int f() override { return 2; } };
}
int main() {
  D d;
  B* p = &d;
  return p->f() + d.b == 12 ? 0 : 1;
}
