// expect: exit 0
// [new.delete.placement]/2 (S70, MODEL.md 9.1's S70 [I], docs/UNCLEAR.md): the non-allocating form has no precondition and returns its
// argument; for the null pointer value there is no region of storage, so no object is created and the result is null
#include <new>
int main() { void* p = operator new(sizeof(int), static_cast<void*>(nullptr)); return p == nullptr ? 0 : 1; }
