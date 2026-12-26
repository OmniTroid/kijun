// expect: ill-formed
// [basic.lookup.general]/1, /4: as a type too, x is ambiguous: the class of A and the variable of B,
// found by two searches, are not one entity
namespace A { struct x { int v = 1; }; }
namespace B { int x = 1; }
using namespace A;
using namespace B;
int main() { x y; return y.v; }
