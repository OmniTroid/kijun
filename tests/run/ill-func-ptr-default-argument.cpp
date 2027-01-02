// expect: ill-formed: line 4: a call through an expression of type int(*)(int) takes 1 argument(s), 0 given
// [dcl.fct.default]/3 (S92): default arguments are no part of the function type, so a call through a pointer supplies none
int g(int x = 4) { return x; }
int main() { int (*p)(int) = g; return p(); }
