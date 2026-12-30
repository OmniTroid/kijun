// expect: exit 0
// [expr.new]/10, /20 (S63, before later-placement-new-nonplacement.cpp): a new-expression without a new-placement selects
// operator new(std::size_t), an allocating form <new> redeclares ([new.delete.single]/1), and creates an object with dynamic
// storage duration
#include <new>
int main() { int* p = new int(3); int r = *p == 3 ? 0 : 1; delete p; return r; }
