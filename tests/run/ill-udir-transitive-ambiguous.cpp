// expect: ill-formed
// [namespace.udir]/5, first example: the directive in N is active in f's block through the one
// there ([basic.lookup.unqual]/1), so both M::i and N::i are found ([basic.lookup.general]/1)
namespace M {
  int i;
}
namespace N {
  int i;
  using namespace M;
}
void f() {
  using namespace N;
  i = 7;
}
int main() { return 0; }
