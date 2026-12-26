// expect: exit 12
// [class.mfct]/2, [dcl.meaning.general]/3: void N::C::f() defines a member function of a class of
// N outside N; [class.pre]/3: struct N::D { ... }; defines a class declared in N
namespace N {
  int base = 10;
  struct C { int v = 1; int f(); };
  struct D;
}
int N::C::f() { return v + base; }      // N::base
struct N::D { int g() { return base + 1; } };
int main() { N::C c; N::D d; return c.f() + d.g() - 10; }
