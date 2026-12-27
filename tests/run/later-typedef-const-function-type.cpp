// expect: not in the reference yet
// [dcl.fct]/1: the return type of a function type, its const included, is part of it (`FKivE`), which the
// subset's function types do not hold
#include <typeinfo>
typedef const int CI;
int main() { return typeid(CI()) == typeid(int()); }
