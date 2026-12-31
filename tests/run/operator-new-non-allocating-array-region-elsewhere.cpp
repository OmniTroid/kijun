// expect: exit 0
// [intro.object]/3, /13, /16, [basic.life]/2 (S76): an int a placement new-expression created at b + 8 of the array of unsigned char
// does not overlap the call's region at b, so the int the write through the result needs is created there as before S76 (the
// array providing storage), and both ints are read
#include <new>
int main() {
  unsigned char* b = new unsigned char[16];
  int* q = new (b + 8) int(5);
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 3;
  int r = *p + *q;
  delete[] b;
  return r - 8;
}
