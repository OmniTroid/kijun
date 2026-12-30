// expect: exit 0
// [intro.object]/16, [basic.life]/9 (S70): a placement new-expression whose placement argument is the non-allocating call's result,
// before any operation chose its objects: the empty set, so the argument points to x, which the new int transparently replaces
#include <new>
int main() { int x = 1; void* q = operator new(sizeof(int), &x); int* p = new (q) int(7); return x == 7 && p == &x ? 0 : 1; }
