// expect: not in the reference yet
// [basic.life]/2 (S69, docs/UNCLEAR.md): an array of one int created in the storage of `buf[1]` ends the lifetime of `buf`, whose
// storage it partly reuses; whether `buf[0]` is still within its lifetime is unclear
#include <new>
int main() { int buf[2] = {1, 2}; new (buf + 1) int[1]{5}; int r = buf[0]; new (&buf) int[2]{1, 2}; return r - 1; }
