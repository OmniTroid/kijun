// expect: exit 3
// [expr.new], [expr.delete] (S64): a constructor allocating an array and a destructor deleting it, for each element of an
// array new-expression; the elements destroyed by the array delete expression
struct M { int* q; M() : q(new int[3]{1, 2, 3}) {} ~M() { delete[] q; } };
int main() { M* m = new M[2]; int v = m[1].q[2]; delete[] m; return v; }
