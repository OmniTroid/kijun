// expect: undefined
// [expr.delete]/2 (S66): the operand of an array delete expression shall be the null pointer value or a pointer value that
// resulted from a previous array new-expression whose allocation function was not a non-allocating form; this one's was
// operator new[](std::size_t, void*), in place of an array with automatic storage duration
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[2]{3, 4}; delete[] p; return 0; }
