// expect: ill-formed
// [dcl.fct.spec]/1: at most one `virtual` keyword in a decl-specifier-seq
struct A { virtual virtual int f() { return 1; } };
int main() { A a; return a.f(); }
