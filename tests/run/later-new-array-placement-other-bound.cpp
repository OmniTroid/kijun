// expect: not in the reference yet
// [intro.object]/2, [basic.life]/9 (S66): an array object of three int created in the storage of an array of two, which needs
// objects of other types in an object's storage (byte-level memory)
#include <new>
int main() { int buf[4] = {1, 2, 3, 4}; int* p = new (buf) int[3]{5, 6, 7}; return p[2]; }
