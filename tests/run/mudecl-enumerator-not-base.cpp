// expect: exit 0
// [namespace.udecl]/3: a using-declarator in a member-declaration that names an enumerator need not have
// a nested-name-specifier naming a base class: an enumerator of a member enumeration of an unrelated
// class, and one of a namespace's enumeration
struct C { enum { e = 5 }; };
namespace N { enum E { f = 3 }; }
struct D {
  using C::e;
  using N::f;
  int v = e * 1 + f * 1;
};
int main() {
  D d;
  return d.v == 8 && D::e == 5 ? 0 : 1;
}
