// expect: exit 2
// [expr.new]/11, /24, [expr.delete]/2 (S64; before, the array new-expression stopped, later-new-array.cpp): an array
// new-expression with a braced-init-list, its result a pointer to the initial element, deleted by an array delete expression
int main() { int* p = new int[2]{1, 2}; int v = p[1]; delete[] p; return v; }
