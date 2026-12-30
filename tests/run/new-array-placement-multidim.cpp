// expect: exit 9
// [expr.new]/11, [intro.object]/2 (S66): an array placement new-expression in place of a row of a two-dimensional array (an array
// element), and one creating an array of arrays in place of the whole array, whose result points to its first row
#include <new>
int main() { int b[2][3] = {}; int* p = new (b[1]) int[3]{1, 2, 3}; new (b) int[2][3]{{4}, {5}}; return p[2] + b[1][0] + b[0][0]; }
