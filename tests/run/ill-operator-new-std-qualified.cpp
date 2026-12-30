// expect: ill-formed
// [basic.stc.dynamic.general]/1, [namespace.qual]/1 (S67): <new> declares the allocation functions in the global namespace, not
// in std
#include <new>
int main() { void* p = std::operator new(4); return p ? 0 : 1; }
