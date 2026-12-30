// expect: not in the reference yet
// a placement argument that points past the end of an array, to no object of the array
#include <new>
struct S { int a[2]; int b; };
int main() { S s{{1, 2}, 3}; int* p = new (s.a + 2) int(4); return *p; }
