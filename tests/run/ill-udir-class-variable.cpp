// expect: ill-formed
// [namespace.qual]/4 (note), [basic.lookup.general]/1, /4: the class x of A is not discarded because
// of the variable x of B found by another search: ambiguous
namespace A { struct x { }; }
namespace B { int x = 1; }
using namespace A;
using namespace B;
int main() { return x; }
