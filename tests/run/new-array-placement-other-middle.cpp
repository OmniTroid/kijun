// expect: exit 5
// [basic.life]/2 (S69; before, not in the reference yet): an array of one int created in the storage of the second element of an
// array of two; `buf[0]` is not read (later-storage-reuse-element-not-reused.cpp)
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf + 1) int[1]{5}; return p[0]; }
