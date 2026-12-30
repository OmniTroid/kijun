// expect: ill-formed
// [expr.new]/8.1 (S65's [I]): the constant bound 1e30 makes the allocated object exceed the maximum size: ill-formed
#include <new>
int main() { int* p = new int[1e30]; delete[] p; return 0; }
