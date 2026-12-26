// expect: exit 0
// [namespace.unnamed]/1: an unnamed namespace in a named one, found by N::v and unqualified in N
namespace N {
  namespace { int v = 2; }
  int f() { return v; }
}
int main() { return N::v + N::f() == 4 ? 0 : 1; }
