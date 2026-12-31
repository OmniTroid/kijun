// expect: undefined
// [basic.align]/1 (S77): the buffer is aligned to 4 bytes, so its byte at offset 1 never meets the alignment of int
#include <new>
int main() {
  alignas(4) unsigned char buf[8];
  int* p = new (buf + 1) int(3);
  return *p;
}
