// expect: ill-formed: line 4: sizeof applied to an expression of function type ([expr.sizeof]/1)
// [expr.sizeof]/1 (S92): not to an expression of function type
int g(int x) { return x; }
int main() { return sizeof(g); }
