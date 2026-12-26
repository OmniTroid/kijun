// expect: exit 0
// [namespace.udecl]/7: a using-declaration that names an enumerator of a member enumeration need not be
// a member-declaration, at namespace scope and at block scope
struct S {
  enum E { e = 4, f = 5 };
  enum class G { g = 6 };
};
using S::e;
int main() {
  using S::f;
  using S::G::g;
  return e + f + (int)g == 15 ? 0 : 1;
}
