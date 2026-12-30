// expect: ill-formed
// [expr.new]/8, [implimits] (S64): the size of the allocated object, 2^63 bytes, would exceed the implementation-defined
// maximum (DESIGN.md component 1: 2^63 - 1 bytes)
int main() { int* p = new int[0x2000000000000000]; delete[] p; return 0; }
