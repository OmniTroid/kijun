// expect: not in the reference yet
// [expr.new]/8 (S64): the std::bad_array_new_length an invalid bound throws, without the implementation's <new>
int main() { int n = -1; try { int* p = new int[n]; delete[] p; } catch (...) { return 0; } return 1; }
