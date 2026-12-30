// expect: ill-formed
// [expr.new]/8 (S64): the bound is implicitly converted to std::size_t, and a pointer does not convert to it
int main() { int a = 1; int* q = &a; int* p = new int[q]; delete[] p; return 0; }
