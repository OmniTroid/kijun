// expect: exit 2
// [expr.typeid]/1, /3, [stmt.dcl]/3: block variables of reference type with static storage duration bound to type_info objects, a
// polymorphic typeid of a static object (S59; before, a stop)
#include <typeinfo>
struct P { virtual ~P() {} };
struct Q : P {};
Q q;
int f() { static const std::type_info& r = typeid(static_cast<P&>(q)); static const std::type_info& s = typeid(int); return (r == typeid(Q)) + (&s == &typeid(int)); }
int main() { return f(); }
