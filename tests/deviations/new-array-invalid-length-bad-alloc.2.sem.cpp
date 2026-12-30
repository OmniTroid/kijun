// expect: exit 1
// [expr.new]/8, [new.badlength] (S64): the braced-init-list provides for more elements than the bound's value at run time
#include <new>
int t(int n) { try { int* p = new int[n]{1, 2, 3}; delete[] p; return 0; } catch (std::bad_array_new_length&) { return 1; } catch (std::bad_alloc&) { return 2; } }
int main() { return t(2); }
