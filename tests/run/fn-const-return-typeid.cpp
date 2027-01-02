// expect: exit 0
// [dcl.fct]/1 (S93; before, a stop): the return type of a function type, its const included, is part of it: `CI()` with
// `typedef const int CI;` is `const int()`, not `int()` (`FKivE`)
#include <typeinfo>
typedef const int CI;
int main() { return typeid(CI()) == typeid(int()); }
