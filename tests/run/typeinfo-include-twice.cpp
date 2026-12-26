// expect: exit 0
// [using.headers]/2: a header included more than once has no effect different from being included once
#include <typeinfo>
#include <typeinfo>
int main() { std::bad_cast b; std::bad_typeid t; return 0; }
