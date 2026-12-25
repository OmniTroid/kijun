// expect: exit 4
// [basic.scope.pdecl]/1: the locus of the parameter T is immediately after its declarator, so in its
// own default argument T is the parameter, which hides the typedef-name; sizeof(T) is the size of an
// int, an unevaluated operand ([dcl.fct.default]/9).
typedef char T;
int f(int T = sizeof(T)) { return T; }
int main() { return f(); }
