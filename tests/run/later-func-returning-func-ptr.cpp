// expect: not in the reference yet
// [dcl.fct] (S92): a function returning a pointer to function, declared with a parenthesized function declarator
int g(int x) { return x; }
int (*h())(int) { return g; }
int main() { return h()(0); }
