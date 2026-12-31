// expect: exit 0
// [dcl.align]/1, [class.mem.general] (S77): a data member's alignment-specifiers align its offset within its class, and the
// class's alignment covers it, so a buffer member of a complete object meets the alignment of the object created there
#include <new>
struct S { char c; alignas(int) unsigned char buf[8]; };
static_assert(sizeof(S) == 12 && alignof(S) == 4);
S gs;
int main() {
  S s;
  int* p = new (s.buf) int(3);
  int* q = new (gs.buf + 4) int(4);
  return (*p - 3) + (*q - 4);
}
