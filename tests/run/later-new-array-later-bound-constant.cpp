// expect: not in the reference yet
// [expr.new]/6 (S64): a later bound that is a constant-expression other than a literal
const int N = 3;
typedef int R[3];
int main() { int n = 2; R* p = new int[n][N]; delete[] p; return 0; }
