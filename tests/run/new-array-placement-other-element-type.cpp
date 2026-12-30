// expect: exit 6
// [basic.life]/2 (S69; before, not in the reference yet): an array of int created in the storage of an array of long, of another
// element type, which it does not transparently replace
#include <new>
int main() { long buf[2] = {1, 2}; int* p = new (buf) int[2]{5, 6}; return p[1]; }
