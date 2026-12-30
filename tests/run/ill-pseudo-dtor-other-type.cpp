// expect: ill-formed
// [basic.lookup.qual.general]/4, [expr.ref]/4 (S61): the pseudo-destructor named is of another scalar type than the object
// expression's
using L = long;
int main() { int i = 1; i.~L(); return 0; }
