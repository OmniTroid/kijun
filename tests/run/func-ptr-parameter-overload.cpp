// expect: exit 0
// [dcl.fct]/5, [over.dcl] (S92): parameters of two pointer to function types make two overloads, chosen by the argument's type
int g(int x) { return x; }
long h(int x) { return x; }
int f(int (*)(int)) { return 1; }
int f(long (*)(int)) { return 2; }
int main() { return f(g) == 1 && f(&h) == 2 ? 0 : 1; }
