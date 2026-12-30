// expect: undefined
// [expr.new]/8, [basic.compound]/3 (S64): an array of no elements has no first element: the result points past its end
int main() { int* p = new int[0]; int v = *p; delete[] p; return v; }
