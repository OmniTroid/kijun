// expect: not in the reference yet
// [class.default.ctor]/4: E's implicitly-defined default constructor would be constexpr, calling
// std::exception's, so e could be constant-initialized ([basic.start.static]/2)
#include <typeinfo>
struct E : std::exception { int v = 1; };
E e;
int main() { return e.v - 1; }
