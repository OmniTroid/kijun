// expect: exit 0
// [intro.object]/16, [new.delete.placement]/2 (S70; before, not in the reference yet): an explicit call of the non-allocating form
// operator new(std::size_t, void*) returns its argument ("Returns: ptr"); the objects its invocation implicitly creates in the region
// are chosen at the first operation whose definedness depends on them, and here none does: the empty set
#include <new>
int main() { int x = 1; void* p = operator new(sizeof(int), &x); return p == &x ? 0 : 1; }
