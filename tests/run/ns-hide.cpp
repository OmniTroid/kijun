// expect: exit 0
// [basic.lookup.unqual]/2: the innermost scope that declares the name; a block variable hides a
// namespace member, a member of an inner namespace one of an outer, and `::x` names the global x
// ([expr.prim.id.qual]/4: the nested-name-specifier `::` designates the global namespace)
int x = 1;
namespace N {
  int x = 2;
  namespace M {
    int x = 3;
    int f() { return x; }
    int g() { int x = 4; return x; }
    int h() { return ::x + N::x * 10; }
  }
  int k() { return x; }
}
int main() {
  int x = 5;
  if (N::M::f() != 3) return 1;
  if (N::M::g() != 4) return 2;
  if (N::M::h() != 21) return 3;
  if (N::k() != 2) return 4;
  if (::x != 1 || x != 5) return 5;
  return 0;
}
