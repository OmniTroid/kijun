// expect: exit 7
// [intro.object]/2, /13, /16, [basic.life]/9, /10 (S76): the pointer argument points to the element b[0], at whose address an int a
// placement new-expression created is; the write through int* needs an int created there, which transparently replaces that int
// (its storage exactly the new int's, both complete objects), so the old pointer refers to the new int
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* q = new (b) int(5);
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 7;
  int r = *q;
  delete[] b;
  return r;
}
