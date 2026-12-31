// expect: undefined
// [intro.object]/13, /14 (S75): the region of 2 bytes in an array new-expression's array of unsigned char holds no int
#include <new>
int main() {
  unsigned char* b = new unsigned char[4];
  int* p = static_cast<int*>(operator new(2, b));
  *p = 1;
  delete[] b;
  return 0;
}
