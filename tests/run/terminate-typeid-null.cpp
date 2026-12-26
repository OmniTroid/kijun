// expect: terminate
// [expr.typeid]/3, [except.handle]/9: the std::bad_typeid thrown for a null pointer value, with no handler,
// invokes std::terminate
#include <typeinfo>
struct A { virtual ~A() {} };
int main() { A* p = nullptr; typeid(*p); return 0; }
