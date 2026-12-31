// expect: undefined
// [basic.life]/2, /8, [intro.memory]/3 (S74): an unsigned char created in the byte the bit-fields s.a and s.b share ends both; reading
// s.b accesses an object whose lifetime has ended
#include <new>
struct S { unsigned char c[2]; unsigned short a : 4; unsigned short b : 4; unsigned short d : 8; };
int main() { S s{{1, 2}, 3, 4, 5}; new (s.c + 2) unsigned char(7); int r = s.b; new (&s) S{}; return r; }
