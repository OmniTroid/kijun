// expect: not in the reference yet
// [dcl.fct], [conv.func]: a pointer to function
int g(int x) { return x; }
int main() { int (*p)(int) = g; return p(3); }
