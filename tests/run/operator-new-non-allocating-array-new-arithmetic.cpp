// expect: exit 0
// [intro.object]/13, /16, [expr.add]/4 (S75): pointer arithmetic on the result of a non-allocating call in an array
// new-expression's array of unsigned char of 16 bytes chooses the maximal array of int that fits there, four elements
#include <new>
int main() {
  unsigned char* b = new unsigned char[16];
  int* p = static_cast<int*>(operator new(16, b));
  int* q = p + 3;
  *q = 4;
  p[0] = 1;
  int r = p[0] + q[0];
  delete[] b;
  return r - 5;
}
