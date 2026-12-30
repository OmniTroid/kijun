// expect: exit 5
// [expr.new]/8, [basic.life]/2 (S66, docs/UNCLEAR.md): an array placement new-expression of no elements occupies no storage, reuses
// none and ends no lifetime: its value is the placement argument's, and the elements of the array it points into keep their values
#include <new>
int n = 0;
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[n]; return (p == buf) + 2 * buf[1]; }
