// expect: ill-formed
// [basic.scope.pdecl]/1, [dcl.fct.default]/9: in its own default argument x is the parameter, which a
// default argument does not name as a potentially-evaluated expression.
int x = 1;
int f(int x = x) { return x; }
int main() { return f(); }
