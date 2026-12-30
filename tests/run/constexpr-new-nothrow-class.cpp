// expect: exit 0
// [expr.const.core]/2 (S65): a nothrow form in a constexpr constructor, its storage deallocated by the constexpr destructor
#include <new>
struct S { int* p; constexpr S() : p(new (std::nothrow) int(5)) {} constexpr ~S() { delete p; } };
constexpr int f() { S s; return *s.p; }
static_assert(f() == 5);
int main() { return 0; }
