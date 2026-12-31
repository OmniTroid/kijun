// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over bytes whose values the machine does not know (padding, the bytes of a pointer or a bit-field, storage of an object whose lifetime ended, or an object of a class type), with no value written since, is not in the reference yet
// [intro.object]/13, [basic.types.general]/2 (S80): an int created over a struct's first member and its padding, whose bytes have
// unspecified values the machine does not know
#include <new>
struct S { char a; int b; };
int main() { S s{1, 2}; int* p = static_cast<int*>(operator new(sizeof(int), &s)); return *p == 1 ? 0 : 1; }
