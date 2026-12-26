// expect: exit 0
// [namespace.udecl]/10, [basic.lookup.general]/1: a using-declarator of N that names N's own x names the
// declaration of the scope it inhabits, one entity, which the search finds once
namespace N {
  int x = 6;
  using N::x;
  int g() { return x; }
}
int main() { return N::g() == 6 && N::x == 6 ? 0 : 1; }
