// expect: ill-formed
// [dcl.inline]/4: a definition of g is reachable at its first declaration as inline
int g() { return 4; }
inline int g();
int main() { return g(); }
