// expect: exit 7
// [intro.object]/3 (S69): the active member of a union, an array of unsigned char, provides storage for two int objects
#include <new>
union U { unsigned char c[8]; double d; };
int main() { U u{}; int* p = new (u.c) int(3); int* q = new (u.c + 4) int(4); return *p + *q; }
