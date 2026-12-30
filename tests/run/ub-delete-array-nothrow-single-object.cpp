// expect: undefined: an array delete expression whose operand is neither the null pointer value nor the pointer value a previous array new-expression whose allocation function was not a non-allocating form resulted in [expr.delete]/2
// [expr.delete]/2 (S65): the result of the nothrow form of a single-object new-expression deleted by an array delete
// expression
#include <new>
int main() { int* p = new (std::nothrow) int(1); delete[] p; return 0; }
