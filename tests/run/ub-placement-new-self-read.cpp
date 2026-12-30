// expect: undefined
// [basic.life]/2: the storage of i is reused before the new-initializer is evaluated, so i in it reads no object within its
// lifetime
#include <new>
int main() { int i = 1; new (&i) int(i + 1); return i; }
