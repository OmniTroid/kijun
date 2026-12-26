// expect: exit 0
// [namespace.qual]/2, example (the note): BD::a finds A::a through the using-directive of B and through
// the using-declaration of D, one declaration found twice, which is not an ambiguity
// ([basic.lookup.general]/1)
namespace A {
  int a;
}
namespace B {
  using namespace A;
}
namespace C {
  using namespace A;
}
namespace BC {
  using namespace B;
  using namespace C;
}
void f() {
  BC::a++;          // OK, S is { A::a, A::a }
}
namespace D {
  using A::a;
}
namespace BD {
  using namespace B;
  using namespace D;
}
void g() {
  BD::a++;          // OK, S is { A::a, A::a }
}
int main() {
  f();
  g();
  return A::a == 2 ? 0 : 1;
}
