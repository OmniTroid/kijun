// expect: undefined
// [basic.life]/1.4, [basic.compound]/6 (S75): the int implicitly created in an array new-expression's array of unsigned char ends
// with the array's storage; an access through the pointer after delete[] is undefined
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)];
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 3;
  delete[] b;
  return *p;
}
