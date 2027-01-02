// expect: exit 0
// [dcl.fct]/1, [dcl.meaning.general]/8 (S93; before, a stop): a function returning a pointer to function, declared and
// defined with a parenthesized function declarator
int g(int x) { return x; }
int (*h())(int) { return g; }
int main() { return h()(0); }
