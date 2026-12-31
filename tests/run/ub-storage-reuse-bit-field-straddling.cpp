// expect: undefined
// [basic.life]/2, [intro.object]/8 (S74): s.b occupies bits 4 to 9 of the bytes after s.c (Itanium: bits 20 to 25 of s), so in part two
// bytes; an unsigned char created in the first of them overlaps it, which ends its lifetime; reading s.b is undefined
#include <new>
struct S { unsigned char c[2]; unsigned short a : 4; unsigned short b : 6; unsigned short d : 6; };
int main() { S s{{1, 2}, 3, 4, 5}; new (s.c + 2) unsigned char(7); int r = s.b; new (&s) S{}; return r; }
