// expect: unspecified: a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12
// [expr.static.cast]/12 (S77): the non-allocating call returns a pointer to the byte at offset 2 of a buffer aligned to 4 bytes,
// which no int is aligned to: the pointer converted from void* has an unspecified value
#include <new>
int main() {
  alignas(4) unsigned char buf[8];
  int* p = static_cast<int*>(operator new(sizeof(int), buf + 2));
  *p = 5;
  return *p;
}
