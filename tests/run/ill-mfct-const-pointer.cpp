// expect: ill-formed
// [over.match.funcs.general]/4: through a pointer to const
struct S { int m; void f() {} }; int main() { S s{}; const S* p = &s; p->f(); }
