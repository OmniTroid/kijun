// expect: exit 0
// [intro.object]/3, /13, /16 (S75): an array of unsigned char a placement new-expression created at the start of the storage
// operator new returned provides storage; the non-allocating call's region in it gets the int its first access needs
#include <new>
int main() {
  void* m = operator new(16);
  unsigned char* b = new (m) unsigned char[16];
  int* p = static_cast<int*>(operator new(sizeof(int), b + 8));
  *p = 5;
  int r = *p;
  operator delete(m);
  return r - 5;
}
