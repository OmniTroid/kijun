// expect: exit 0
// [namespace.qual], [expr.prim.id.qual]: qualified names of every kind of member of a namespace
extern "C" int putchar(int);
namespace N {
  int x = 1;
  int f() { return 2; }
  struct C { int m = 3; static int s; enum E2 { k = 9 }; };
  int C::s = 4;
  enum class E { e = 5 };
  enum U { u = 6 };
  typedef int T;
  using V = C;
  struct B { int b = 7; };
}
struct D : N::B { int d = 8; };
int main() {
  N::C c;
  N::T t = 10;
  N::V v;
  int N::C::* pm = &N::C::m;
  D d;
  ::N::x = ::N::x + 10;
  if (N::x != 11) return 1;
  if (N::f() != 2) return 2;
  if (c.*pm != 3 || v.m != 3) return 3;
  if (N::C::s != 4) return 4;
  if (static_cast<int>(N::E::e) != 5) return 5;
  if (N::u != 6 || N::U::u != 6) return 6;
  if (t != 10) return 7;
  if (d.b + d.d != 15) return 8;
  if (N::C::k != 9 || sizeof(N::C::m) != sizeof(int)) return 9;
  putchar('o'); putchar('k'); putchar('\n');
  return 0;
}
