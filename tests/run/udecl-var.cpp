// expect: exit 0
// [namespace.udecl]/1, /2 (note): a using-declarator names the declaration of a variable that
// qualified lookup finds, and the name it binds denotes that variable, at namespace scope and at block
// scope ([basic.lookup.general]/3: the search replaces the using-declarator)
namespace N { int x = 2; }
using N::x;
int f() {
  x = x + 1;
  return x;
}
int g() {
  using N::x;
  x = x * 2;
  return N::x;
}
int main() {
  if (f() != 3) return 1;
  if (g() != 6) return 2;
  if (&x != &N::x) return 3;
  return 0;
}
