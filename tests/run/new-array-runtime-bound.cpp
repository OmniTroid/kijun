// expect: exit 7
// [expr.new]/8, /9 (S64): a bound that is not a core constant expression, evaluated when the new-expression is: the
// elements the new-initializer provides for, then the rest value-initialized (zero) as /9's hypothetical element
int f(int n) { int* p = new int[n]{4}; int s = 0; for (int i = 0; i < n; ++i) s += p[i] + 1; delete[] p; return s; }
int main() { return f(3) + f(1) + f(5) - 9 - 5; }
