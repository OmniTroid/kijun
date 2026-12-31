// expect: exit 0
// [intro.object]/13, /16, [basic.align]/1 (S75): a region at offset 4 of an array new-expression's array of unsigned char of 8
// bytes; the start of the array is aligned to at least 8 ([expr.new]: the strictest fundamental alignment of an object type of at
// most 8 bytes), so an int at offset 4 is aligned
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* p = static_cast<int*>(operator new(sizeof(int), b + 4));
  *p = 7;
  int r = *p;
  delete[] b;
  return r - 7;
}
