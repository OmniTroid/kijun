// expect: exit 0
// [intro.object]/3's first example without templates (S69): a char created in storage the array provided for an int ends the
// int's lifetime, the array providing storage for both chars
#include <new>
struct AU { int pad; unsigned char data[4]; };
int f() {
  AU au;
  int* p = new (au.data) int;
  char* c = new (au.data) char();
  char* d = new (au.data + 1) char();
  return *c + *d;
}
int main() { return f(); }
