// expect: exit 0
// [expr.rel]/5 (S92): pointers that compare equal: `<=` and `>=` true, `<` and `>` false
int g(int x) { return x; }
int main() { int (*p)(int) = g, (*q)(int) = &g; return p <= q && p >= q && !(p < q) && !(p > q) ? 0 : 1; }
