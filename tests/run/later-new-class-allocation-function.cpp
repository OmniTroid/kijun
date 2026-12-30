// expect: not in the reference yet
// [class.free], [expr.new]/13 (S63): an allocation function declared as a member of a class
#include <new>
struct S { static void* operator new(std::size_t); };
int main() { return 0; }
