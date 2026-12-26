// expect: ill-formed
// [basic.lookup.general]/1: the enumerators red of A and of B, found through two using-directives, are
// two entities, neither a function: ambiguous
namespace A { enum E { red }; }
namespace B { enum F { red }; }
using namespace A;
using namespace B;
int main() { return red; }
