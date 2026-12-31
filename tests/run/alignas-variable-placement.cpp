// expect: exit 0
// [dcl.align]/1, /4, [basic.align]/1 (S77): a variable's alignment-specifiers give it the alignment they specify; the policy aligns
// a complete object to that and nothing more (DESIGN.md component 1), so an object of a type whose alignment the buffer's start and
// offsets meet can be created there by a placement new-expression and by a non-allocating call; automatic, static, block static and
// static data member buffers, the specifier at the start of the declaration and after the declarator-id
#include <new>
alignas(double) unsigned char g[16];
struct S { alignas(8) static unsigned char m[16]; };
unsigned char S::m alignas(8) [16];
int main() {
  alignas(int) unsigned char a[4];
  int* p = new (a) int(3);
  alignas(8) static unsigned char b[16];
  long* q = new (b + 8) long(4);
  double* d = new (g + 8) double(2.5);
  int* r = static_cast<int*>(operator new(sizeof(int), S::m + 4));
  *r = 5;
  unsigned char c alignas(4) [8];
  int* s = new (c + 4) int(6);
  return (*p - 3) + (*q - 4) + (*d == 2.5 ? 0 : 1) + (*r - 5) + (*s - 6);
}
