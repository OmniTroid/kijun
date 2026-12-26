// expect: ill-formed
// [namespace.unnamed]/1, example: in h, i++ is unique::i or A::unique::i: both appear in the global
// namespace ([basic.lookup.unqual]/2) and they are not one entity ([basic.lookup.general]/1)
namespace { int i; }
namespace A {
  namespace {
    int i;
  }
}
using namespace A;
void h() {
  i++;
}
int main() { return 0; }
