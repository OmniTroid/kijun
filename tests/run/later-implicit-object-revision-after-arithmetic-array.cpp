// expect: not in the reference yet
// [intro.object]/13, /14, [expr.add]/4 (S73): int arithmetic chose an array of int and used its second element; an access through
// T*, whose first member is an int[2], has a member of K (the array of T, the int at the start the first element of that member),
// which the machine does not represent: the element pointers into the old array would have to designate the member's elements
#include <new>
struct T { int a[2]; int c; };
int main() { void* p = operator new(sizeof(T)); int* q = static_cast<int*>(p); q[1] = 1; T* t = static_cast<T*>(p); t->c = 2; int r = t->a[1] + t->c; operator delete(p); return r - 3; }
