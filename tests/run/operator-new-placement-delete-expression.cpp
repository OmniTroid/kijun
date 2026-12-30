// expect: exit 0
// [expr.delete]/2, /6, /10, [new.delete.single]/10, /11 (S67, docs/UNCLEAR.md): a delete-expression of the pointer a placement
// new-expression gave, "a pointer value that resulted from a previous non-array new-expression", in storage operator new returned
// for the size of the object: the destructor, then operator delete(void*, std::size_t) with the value the allocation function
// of the new-expression returned and the size of the deleted object, the preconditions holding
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); } ~S() { putchar('d'); } };
int main() { void* p = operator new(sizeof(S)); S* q = new (p) S(1); delete q; return 0; }
