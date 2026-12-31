// expect: undefined
// [basic.align]/1 (S77): the static buffer is aligned to 8 bytes, its offset 4 never meets an alignment of 8
#include <new>
alignas(8) unsigned char buf[16];
int main() {
  double* p = new (buf + 4) double(3.0);
  return *p == 3.0;
}
