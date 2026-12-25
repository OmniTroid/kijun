// expect: exit 41
// [basic.lookup.qual.general]/3: a qualified name is looked up in its lookup context from the point
// where it appears; in a class not complete there, the search finds the members declared before
// that point, and those of its base classes ([class.member.lookup]/3, /4 and its note). A
// non-static data member is named so in an unevaluated operand ([expr.prim.id.general]/4).
struct B { static const int k = 5; };
struct D : B {
  static const int n = 3;
  static const int m = D::n;
  static const int j = D::k + 1;
  enum { E = 1 };
  static const int e = D::E;
  int x;
  static const int s = sizeof(D::x);
};
int main() { return D::m * 10 + D::j + D::e + D::s; }
