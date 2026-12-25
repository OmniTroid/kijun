// expect: not in the reference yet
// [expr.new]: an array new-expression
int main() { int* p = new int[2]{1, 2}; int v = p[1]; delete[] p; return v; }
