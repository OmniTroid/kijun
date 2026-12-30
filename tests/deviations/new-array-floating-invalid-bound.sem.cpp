// expect: exit 2
// [expr.new]/8.1's first bullet (S65): -0.5 is less than zero before its conversion to std::size_t, so the bound is invalid
// and std::bad_array_new_length is thrown, though the conversion alone would give 0
#include <new>
int main() { double d = -0.5; try { int* p = new int[d]; delete[] p; return 1; } catch (std::bad_array_new_length&) { return 2; } }
