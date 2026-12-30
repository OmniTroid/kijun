// expect: undefined
// [intro.object]/13, /14, [basic.lval]/11 (S70): the write through int* needs the result to point to an object type-accessible through
// int (x itself with the empty set, or an int created over it), and the write through float* one type-accessible through float: no set
// of implicitly created objects gives both (an int and a float at one address would overlap without one being nested within the
// other, [intro.object]/9), so the behavior is undefined whatever the choice; the machine chooses the empty set at the first write
#include <new>
int main() { int x = 1; void* q = operator new(sizeof(int), &x); *static_cast<int*>(q) = 2; *static_cast<float*>(q) = 1.0f; return 0; }
