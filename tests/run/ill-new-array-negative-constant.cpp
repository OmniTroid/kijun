// expect: ill-formed
// [expr.new]/8 (S64): the bound's value is less than zero before its conversion to std::size_t, and the expression is a
// potentially evaluated core constant expression
int main() { int* p = new int[-1]; delete[] p; return 0; }
