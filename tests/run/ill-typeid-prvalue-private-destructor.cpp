// expect: ill-formed
// [expr.typeid]/5, [class.temporary]/1: the destructor of the materialized temporary is not accessible
#include <typeinfo>
class X { ~X() {} public: X() {} };
int main() { return typeid(X()) == typeid(int) || typeid(X{}) == typeid(X) ? 0 : 1; }
