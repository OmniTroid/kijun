// expect: ill-formed
// [namespace.qual]/1, example: AB::i finds A::i and B::i, which are not one entity: the use is
// ambiguous ([basic.lookup.general]/1)
namespace A { int i; }
namespace B { int i; }
namespace AB {
  using namespace A;
  using namespace B;
}
int main() {
  AB::i++;
  return 0;
}
