// expect: ill-formed
// [dcl.typedef]/5: recursively: a named member class with a member function
typedef struct { struct In { int g() { return 1; } } n; } W;
int main() { W w{}; return w.n.g() - 1; }
