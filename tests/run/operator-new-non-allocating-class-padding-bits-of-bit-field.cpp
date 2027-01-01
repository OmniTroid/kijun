// expect: exit 7
// [obj.lifetime]/5, [basic.types.general]/2, [class.bit]/1 (S84; padOfBits): a C created over bytes whose byte 0 is 0x5a: x gets its
// low four bits (10), and the four padding bits above it keep the storage's bits (5), so C's byte 0 reads 0x5a
#include <new>
struct C { unsigned x : 4; char c; short s; };
int main() {
  alignas(C) unsigned char buf[4] = {0x5a, 1, 2, 0};
  C* q = static_cast<C*>(operator new(sizeof(C), &buf));
  int c0 = q->c;
  unsigned x = q->x;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(q));
  return (*p == 0x5a ? 7 : (*p == 0x0a ? 8 : 9)) + c0 - 1 + (x == 10 ? 0 : 100);
}
