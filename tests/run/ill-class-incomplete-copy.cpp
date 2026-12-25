// expect: ill-formed
// [conv.lval]/1: copying an object of incomplete type
struct S; void g(S* p, S* q) { *p = *q; } int main() { return 0; }
