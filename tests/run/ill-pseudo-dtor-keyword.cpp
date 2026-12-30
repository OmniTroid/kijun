// expect: ill-formed
// [expr.prim.id.unqual] (S61): `~` followed by `int`, which is no type-name, is not a destructor name
int main() { int i = 1; i.~int(); return 0; }
