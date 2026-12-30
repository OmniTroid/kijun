// expect: ill-formed
// [expr.new]/8 (S64): the bound is implicitly converted to std::size_t, and std::nullptr_t does not convert to it
int main() { int* p = new int[nullptr]; delete[] p; return 0; }
