// expect: not in the reference yet
// [intro.object]/3, [basic.lval]/11 (S69): a read of an element of an array of unsigned char whose storage holds an int the array
// provides storage for: an access to the int's object representation, which needs byte-level memory
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() { W w{}; new (w.c) int(3); return w.c[0] == 3 ? 0 : w.c[3] == 3 ? 0 : 1; }
