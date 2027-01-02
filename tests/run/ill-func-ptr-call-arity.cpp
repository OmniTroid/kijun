// expect: ill-formed: line 4: a call through an expression of type int(*)(int) takes 1 argument(s), 2 given
// [expr.call]/7 (S92): a call through a pointer initializes the parameters of its function type, one per argument
int g(int x) { return x; }
int main() { int (*p)(int) = g; return p(1, 2); }
