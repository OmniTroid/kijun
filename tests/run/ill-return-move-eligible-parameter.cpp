// expect: ill-formed
// [expr.prim.id.unqual]/15: a parameter, parenthesized, is move-eligible too (variables that belong to a parameter scope
// have automatic storage duration, [basic.stc.auto]/1)
int& f(int x) { return (x); }
int main() { return 0; }
