// expect: exit 0
// [expr.new]/20, [new.delete.single]/5 (S65; before, a stop): a placement new-expression whose new-placement, an object of
// type std::nothrow_t, selects operator new(std::size_t, const std::nothrow_t&), the nothrow allocating form; its storage is
// released by the delete-expression's operator delete(void*, std::size_t) ([new.delete.single]/6, /10)
#include <new>
int main() { std::nothrow_t nt; int* p = new (nt) int(1); int r = *p; delete p; return r - 1; }
