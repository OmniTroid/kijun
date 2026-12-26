// expect: ill-formed
// [basic.lookup.general]/1: a function of A and a variable of B found through two using-directives
// are not all functions and not one entity: ambiguous
namespace A { int f(int) { return 1; } }
namespace B { int f = 2; }
using namespace A;
using namespace B;
int main() { return f; }
