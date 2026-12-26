// expect: exit 7
// [basic.lookup.qual.general]/1: the lookup of a name followed by `::` considers only namespaces and
// types, so a variable N of the block scope does not hide namespace N there, nor a variable C the class
namespace N { int x = 3; struct C { static int s; }; int C::s = 4; }
int main() {
  int N = 0;
  int C = 0;
  using M = N::C;
  return N::x + M::s + N + C;
}
