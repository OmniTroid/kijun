// expect: exit 0
// [basic.lookup.unqual]/2, [class.derived.general]/2: base classes, virtual functions and member access
// with class names found through using-directives
namespace L { struct Base { virtual int f() const { return 1; } }; }
namespace M { using namespace L; struct Derived : Base { int f() const override { return 5; } }; }
using namespace M;
int call(const Base& b) { return b.f(); }
int main() {
  Derived d;
  return call(d) == 5 ? 0 : 1;
}
