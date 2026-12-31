// expect: exit 0
// [intro.object]/13, /16, [expr.new] (S75, S76: a stop at the read; S80; MODEL.md 9.4's S80 [I]): the int created over the bytes of
// `new unsigned char[4]()`, value-initialized to zero, has the value 0
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)]();
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  int r = *p;
  delete[] b;
  return r;
}
