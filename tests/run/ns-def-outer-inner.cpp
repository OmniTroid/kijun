// expect: exit 21
// [namespace.def.general]/3: namespace-definitions nest; in Inner::f the name i is Outer::i, declared
// before it, and in Inner::g it is Inner::i, which hides it ([basic.lookup.unqual]/2)
namespace Outer {
  int i;
  namespace Inner {
    void f() { i++; }           // Outer::i
    int i;
    void g() { i++; }           // Inner::i
  }
}
int main() {
  Outer::Inner::f();
  Outer::Inner::f();
  Outer::Inner::g();
  return Outer::i * 10 + Outer::Inner::i;
}
