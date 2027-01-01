// Probe of docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3 entry on a created object's padding bits (S84): a C created over bytes
// whose byte 0 is 0x5a, x its four low bits, four padding bits above. Same commands as obj-lifetime-5-created-padding.3.cpp.
// Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 7 everywhere (byte 0 read 0x5a: the padding bits kept), no sanitizer
// report. kijun: exit 7.
#include <new>
struct C { unsigned x : 4; char c; short s; };
int main() {
  alignas(C) unsigned char buf[4] = {0x5a, 1, 2, 0};
  C* q = static_cast<C*>(operator new(sizeof(C), &buf));
  int c0 = q->c; unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(q));
  return (*p == 0x5a ? 7 : (*p == 0x0a ? 8 : 9)) + c0 - 1;
}
