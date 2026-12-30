// expect: exit 5
// [basic.life]/2 (S69; before, not in the reference yet): an array of one int created in the storage of an int that is not an
// array element
#include <new>
int main() { int x = 1; int* p = new (&x) int[1]{5}; return p[0]; }
