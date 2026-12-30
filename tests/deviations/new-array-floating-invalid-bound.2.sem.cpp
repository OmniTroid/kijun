// expect: exit 2
// [expr.new]/8.1's third bullet (S65's [I], docs/UNCLEAR.md): 1e30 elements exceed the maximum size of an allocated object,
// which makes the bound invalid before [conv.fpint]/1's undefined conversion: std::bad_array_new_length
#include <new>
int main() { double d = 1e30; try { int* p = new int[d]; delete[] p; return 1; } catch (std::bad_array_new_length&) { return 2; } }
