// expect: not in the reference yet
// [intro.object]/2, [basic.life]/9 (S66): an array of one int created in the storage of the second element of an array of two,
// which needs objects of other types in an object's storage (byte-level memory)
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (buf + 1) int[1]{5}; return p[0] + buf[0]; }
