// expect: ill-formed
// [dcl.spec.general]/2: at most one inline in a decl-specifier-seq
inline inline int v = 1;
int main() { return v; }
