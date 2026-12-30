// expect: not in the reference yet
// a placement new-expression into the storage of an object under destruction, from its destructor's body
#include <new>
struct S { int v; S() : v(1) {} ~S() { if (v == 1) new (this) S; } };
int main() { S s; s.~S(); return 0; }
