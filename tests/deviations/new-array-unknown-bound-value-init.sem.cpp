// expect: exit 0
// [expr.new]/7 (S65's [I], docs/UNCLEAR.md): `()` supplies no initial element, so the array of unknown bound has none
#include <new>
int main() { int* p = new int[](); delete[] p; return 0; }
