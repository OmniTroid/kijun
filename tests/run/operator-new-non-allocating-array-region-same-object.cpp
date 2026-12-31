// expect: exit 0
// [intro.object]/16, [new.delete.placement]/2 (S76): the pointer argument points to an int a placement new-expression created in the
// array of unsigned char; the read and the write through the result are defined with the empty set (that int), so implicit object
// creation creates nothing, the int keeps its value and sees the write
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* q = new (b) int(5);
  int* p = static_cast<int*>(operator new(sizeof(int), q));
  int r = *p;
  *p = 6;
  r = r * 10 + *q;
  delete[] b;
  return r - 56;
}
