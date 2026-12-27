// expect: ill-formed
// [dcl.init.ref]/5: a reference member to a non-const type does not bind a temporary
struct N { int& r; };
int main() { N n{1}; return 0; }
