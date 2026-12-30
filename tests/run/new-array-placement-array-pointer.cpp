// expect: exit 7
// [basic.life]/9, /10 (S66): a placement argument that points to the array object itself, not to its first element, designates the
// same storage, so the new array object replaces the old one as for its first element's pointer
#include <new>
int main() { int buf[2] = {1, 2}; int* p = new (&buf) int[2]{3, 4}; return p[1] + buf[0]; }
