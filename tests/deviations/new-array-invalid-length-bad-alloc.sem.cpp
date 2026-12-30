// expect: exit 1
// [expr.new]/8, [new.badlength] (S64): a bound less than zero at run time: the new-expression throws an exception of a type
// that would match a handler of type std::bad_array_new_length
#include <new>
int t(int n) { try { int* p = new int[n]; delete[] p; return 0; } catch (std::bad_array_new_length&) { return 1; } catch (std::bad_alloc&) { return 2; } }
int main() { return t(-1); }
