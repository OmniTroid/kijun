// expect: unspecified: relational comparison of unequal pointers to functions [expr.rel]/5
// [expr.rel]/5 and its note (S92): a relational operator applied to unequal function pointers yields an unspecified result
int g(int x) { return x; }
int h(int x) { return -x; }
int main() { int (*p)(int) = g, (*q)(int) = h; return p < q; }
