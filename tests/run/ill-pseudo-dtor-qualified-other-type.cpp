// expect: ill-formed
// [expr.ref]/4 (S61): the nested-name-specifier and the type-name name `long`, the object expression is of type `int`
using L = long;
int main() { int i = 1; i.L::~L(); return 0; }
