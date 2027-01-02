// expect: ill-formed: line 4: a pointer to function is no pointer to a completely-defined object type
// [expr.add]/2 (S92): no difference of pointers to functions
int g(int x) { return x; }
int main() { int (*p)(int) = g, (*q)(int) = g; return p - q; }
