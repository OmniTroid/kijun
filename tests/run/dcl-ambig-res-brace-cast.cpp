// expect: exit 0
// [dcl.ambig.res]/1, [expr.type.conv]/1: `Q q(M{1});` is a variable initialized by an explicit type conversion, not a
// function declaration: no parameter-declaration has a braced-init-list after its decl-specifiers (before S44 called
// ill-formed, "expected ')'", a bug), also qualified, with a type keyword, at namespace scope and as a block static
namespace N { struct M { int v; }; }
struct Q { int k; Q(N::M m) : k(m.v) {} Q(int i) : k(i) {} };
using M = N::M;
Q a(N::M{1});
int main() {
  Q q(M{2});
  Q r(int{3});
  static Q s(::N::M{4});
  return a.k + q.k + r.k + s.k - 10;
}
