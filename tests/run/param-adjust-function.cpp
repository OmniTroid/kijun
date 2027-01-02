// expect: exit 6
// [dcl.fct]/5 (S93; before, a stop): a parameter of function type, `int h(int)`, is adjusted to "pointer to function",
// which a function and its address initialize
int g(int x) { return x + 1; }
int f(int h(int)) { return h(2); }
int main() { return f(g) + f(&g); }
