// expect: ill-formed
// [expr.new]/8 (S64): the braced-init-list provides initializers for more elements than the constant bound
int main() { int* p = new int[2]{1, 2, 3}; delete[] p; return 0; }
