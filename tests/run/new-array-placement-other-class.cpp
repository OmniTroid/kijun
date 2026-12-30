// expect: exit 7
// [basic.life]/2 (S69): an array of a class created in the storage of an array of long, of another element type
#include <new>
struct P { int a; int b; };
int main() { long buf[2] = {1, 2}; P* p = new (buf) P[2]{{1, 2}, {3, 4}}; return p[0].a + p[1].b + (p[1].a - 1); }
