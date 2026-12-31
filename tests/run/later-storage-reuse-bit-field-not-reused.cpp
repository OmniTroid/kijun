// expect: not in the reference yet
// [basic.life]/2, [intro.memory]/3 (S74): an unsigned char in the byte of the bit-fields s.a and s.b ends them and s; s.d, in the next
// byte, was not reused, S69's undecided question (docs/UNCLEAR.md), so reading it stops
#include <new>
struct S { unsigned char c[2]; unsigned short a : 4; unsigned short b : 4; unsigned short d : 8; };
int main() { S s{{1, 2}, 3, 4, 5}; new (s.c + 2) unsigned char(7); int r = s.d; new (&s) S{}; return r - 5; }
