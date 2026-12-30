// expect: exit 0
// [new.delete.array]/9, /10, [expr.new]/16, /17 (S67): the storage an array new-expression of elements without a non-trivial
// destructor obtained from operator new[](std::size_t) released by operator delete[]: no array allocation overhead (DESIGN.md
// component 1's policy, the Itanium C++ ABI's array cookie, only for elements with a non-trivial destructor), so the pointer
// to the first element represents the address of the block, and the size argument the elements' size
int main() {
  int* p = new int[2];
  operator delete[](p);
  int* q = new int[3]{1, 2, 3};
  operator delete[](q, 3 * sizeof(int));
  return 0;
}
