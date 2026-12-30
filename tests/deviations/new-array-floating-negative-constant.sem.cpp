// expect: ill-formed
// [expr.new]/8.1 (S65): the constant bound -0.5 is less than zero before its conversion to std::size_t: invalid, and a
// potentially evaluated core constant expression, so ill-formed
#include <new>
int main() { int* p = new int[-0.5]; delete[] p; return 0; }
