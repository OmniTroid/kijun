// expect: not in the reference yet: implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where the region (4 bytes at offset 4) extends beyond the storage of the complete object (4 bytes), is not in the reference yet
// [intro.object]/13, /16, [basic.compound]/3 (S77): the pointer argument is past the end of the complete object `x`; the region
// after it is storage of no object kijun knows (where objects are placed relative to each other is unspecified), and the draft
// names no rule for the objects created there: a stop, as S69's placement beyond the complete object
#include <new>
int main() {
  int x = 1;
  int* q = static_cast<int*>(operator new(sizeof(int), &x + 1));
  *q = 5;
  return *q + x - 6;
}
