// expect: ill-formed
// [expr.new]/24, [dcl.init.general]/7 (S64): default-initialized elements of type const int, which is not
// const-default-constructible
int main() { const int* p = new const int[2]; delete[] p; return 0; }
