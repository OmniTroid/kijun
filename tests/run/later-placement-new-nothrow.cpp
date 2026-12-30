// expect: not in the reference yet
// [new.syn]: std::nothrow, an extern const variable the implementation's header does not declare (component 12)
#include <new>
int main() { int* p = new (std::nothrow) int(3); return *p; }
