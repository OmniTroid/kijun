// expect: exit 0
// [expr.dynamic.cast]/9: dynamic_cast to a class found through a using-directive, of an object of a
// class of an inline namespace
namespace P { struct B { virtual ~B() { } }; inline namespace V { struct D : B { int v = 3; }; } }
using namespace P;
int main() {
  D d;
  B* b = &d;
  D* p = dynamic_cast<D*>(b);
  return p && p->v == 3 ? 0 : 1;
}
