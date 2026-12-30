// expect: exit 9
// [intro.object]/3, /4 (S69): an array of unsigned char provides storage for two int objects at different offsets; the class
// object and the array stay within their lifetimes, the ints nested within them, so `w.pad` is read
#include <new>
struct W { int pad; unsigned char c[8]; };
int main() { W w{2, {}}; int* p = new (w.c) int(3); int* q = new (w.c + 4) int(4); return *p + *q + w.pad; }
