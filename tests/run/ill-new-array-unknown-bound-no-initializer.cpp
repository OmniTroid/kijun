// expect: ill-formed
// [expr.new]/7 (S64): an array of unknown bound in a new-type-id needs a new-initializer
int main() { int* p = new int[]; delete[] p; return 0; }
