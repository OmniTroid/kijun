// expect: exit 7
// [basic.life]/2 (S69; before, not in the reference yet): an array object of three int created in the storage of an array of
// four, of another bound
#include <new>
int main() { int buf[4] = {1, 2, 3, 4}; int* p = new (buf) int[3]{5, 6, 7}; return p[2]; }
