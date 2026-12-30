// expect: not in the reference yet
// [intro.object]/2, [basic.life]/9 (S66): an array of int created in the storage of an array of long, which needs objects of
// other types in an object's storage (byte-level memory)
#include <new>
int main() { long buf[2] = {1, 2}; int* p = new (buf) int[2]{5, 6}; return p[1]; }
