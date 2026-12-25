// expect: exit 1
// [expr.eq]/5: pointers to (possibly different) members of the same union compare equal, also where
// the comparison is evaluated as a constant expression ([expr.const.core]), here a condition that
// Clang folds
union U { int a; int b; };
int main() { if (&U::a == &U::b) return 1; return 0; }
