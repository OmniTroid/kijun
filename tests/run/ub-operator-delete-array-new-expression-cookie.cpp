// expect: undefined
// [new.delete.array]/9, [expr.new]/16, /17 (S67): elements of a class with a non-trivial destructor follow the array allocation
// overhead (DESIGN.md component 1's policy, the Itanium C++ ABI's array cookie), so the pointer to the first element does not
// represent the address of the block operator new[] allocated
struct S { int v; ~S() {} };
int main() { S* q = new S[2]; operator delete[](q); return 0; }
