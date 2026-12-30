// expect: exit 3
// [expr.new]/1's note, /11 (S64): an array of const int: the result a pointer to const int, its elements initialized by the
// braced-init-list; the operand of delete[] a pointer to a const type ([expr.delete]/2's note)
int main() { const int* p = new const int[2]{1, 2}; int v = p[0] + p[1]; delete[] p; return v; }
