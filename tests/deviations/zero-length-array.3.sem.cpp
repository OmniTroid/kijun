// expect: ill-formed
// [expr.new]/6 (S64): a constant-expression of a noptr-new-declarator, a later bound, shall be greater than zero (the
// example's `new float[n][0]`)
int main() { int n = 2; delete[] new int[n][0]; return 0; }
