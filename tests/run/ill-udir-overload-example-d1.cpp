// expect: ill-formed
// [namespace.udir]/8, example: d1++ is ambiguous, ::d1 or D::d1: D's members appear in the global
// namespace, where ::d1 is declared ([basic.lookup.unqual]/2, [basic.lookup.general]/1)
namespace D {
  int d1;
}
using namespace D;
int d1;
int main() {
  d1++;
  return 0;
}
