// expect: undefined
// [stmt.dcl]/3: control re-enters the declaration recursively while the anonymous union variable is
// being initialized
int depth = 2;
int f() { static union { int n = depth-- > 0 ? f() : 0; char c; }; return n; }
int main() { return f(); }
