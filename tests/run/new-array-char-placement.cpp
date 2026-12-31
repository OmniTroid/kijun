// expect: exit 0
// [intro.object]/3, [basic.life]/2, [expr.new] (S75): an array of char provides no storage ([intro.object]/3 names unsigned char
// and std::byte), so an int a placement new-expression creates at the start of an array new-expression's array of char, aligned
// by [expr.new]'s guarantee for arrays of char, ends the array's lifetime; the storage is released by operator delete[]
// ([new.delete.array]/9: the block operator new[] allocated, which a delete-expression of the array could not release:
// ub-new-array-char-placement-delete.cpp)
#include <new>
int main() {
  char* b = new char[sizeof(int)];
  int* p = new (b) int(3);
  int r = *p;
  operator delete[](b);
  return r - 3;
}
