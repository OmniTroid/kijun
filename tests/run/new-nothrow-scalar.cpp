// expect: exit 3
// [new.syn] (S65; before, a stop): std::nothrow, which the implementation's <new> declares as an inline const variable
// (DESIGN.md component 12), selects the nothrow form operator new(std::size_t, const std::nothrow_t&) ([new.delete.single]/5);
// never failing (DESIGN.md component 1), it returns a non-null pointer, so the object is initialized ([expr.new]/22)
#include <new>
int main() { int* p = new (std::nothrow) int(3); return *p; }
