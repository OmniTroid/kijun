// expect: ill-formed: line 4: a function shall not have a return type of type function ([dcl.fct]/16)
// [dcl.fct]/16: `int (h())(int);` declares h a function returning a function type (S92; before, "expected ')'")
int g(int x) { return x; }
int (h())(int);
int main() { return 0; }
