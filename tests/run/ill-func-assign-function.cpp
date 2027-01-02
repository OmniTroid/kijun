// expect: ill-formed: line 5: a function lvalue is not a modifiable lvalue ([basic.lval]/10)
// [basic.lval]/10, [expr.assign]/2 (S92): a function lvalue is no modifiable lvalue
int g(int x) { return x; }
int h(int x) { return x; }
int main() { g = h; return 0; }
