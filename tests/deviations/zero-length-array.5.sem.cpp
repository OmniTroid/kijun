// expect: ill-formed
// [dcl.array]/1, [dcl.fct]/5 (S93): the bound of a parameter's array declarator is greater than zero before the parameter
// is adjusted to a pointer (the draft's example `void j(int[0]);`)
int f(int a[0]) { return a == nullptr; }
int main() { return f(nullptr); }
