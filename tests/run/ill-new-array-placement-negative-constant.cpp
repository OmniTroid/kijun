// expect: ill-formed
// [expr.new]/8 (S66): a bound that is a potentially evaluated core constant expression with an invalid value makes the program
// ill-formed whatever the allocation function's exception specification, the non-throwing operator new[](std::size_t, void*)'s
// included
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf) int[-1]; return p == nullptr; }
