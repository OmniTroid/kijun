// expect: not in the reference yet
// [expr.new]/24, [dcl.init.general]/8.2 (S64): `()` value-initializing an array of arrays
typedef int R[3];
int main() { int n = 2; R* p = new int[n][3](); int v = p[1][2]; delete[] p; return v; }
