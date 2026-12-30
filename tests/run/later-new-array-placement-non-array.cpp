// expect: not in the reference yet
// [intro.object]/2, [basic.life]/9 (S66): an array of one int created in the storage of an int that is not an array element,
// which needs objects of other types in an object's storage (byte-level memory)
#include <new>
int main() { int x = 1; int* p = new (&x) int[1]{5}; return p[0]; }
