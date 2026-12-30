// expect: not in the reference yet
// [intro.object]/3: an array of unsigned char provides storage for an int a placement new-expression creates in it
#include <new>
int main() { unsigned char buf[4]; int* p = new (buf) int(3); return *p; }
