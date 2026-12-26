// expect: ill-formed
// [namespace.udir]/3: N's members appear in the global namespace, the nearest that contains the
// directive in M and N, where x is declared too: the unqualified search of the global scope finds
// ::x and N::x ([basic.lookup.unqual]/2, [basic.lookup.general]/1)
int x = 1;
namespace N { int x = 2; }
namespace M {
  using namespace N;
  int f() { return x; }
}
int main() { return 0; }
