// expect: exit 0
// [intro.object]/3, /13, /16 (S76): the bytes of new unsigned char[4]() are zero; the int created in the array providing storage
// for it is written before it is read, so its value before the write (from the bytes) is never needed
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)]();
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 1;
  int r = *p;
  delete[] b;
  return r - 1;
}
