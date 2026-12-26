// expect: ill-formed
// [basic.lookup.qual.general]/1: a namespace alias, a namespace-name, is not an expression
namespace A { int x; }
namespace B = A;
int main() { return B; }
