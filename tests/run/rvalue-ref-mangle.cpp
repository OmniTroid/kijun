// expect: exit 7
// Itanium ABI <type> (S90): an rvalue reference is `O`, in the parameter-type-list of the function a local class's name
// is nested in, beside `R` and the `&&` ref-qualifier of a member function (the `type_info` names, S37)
#include <typeinfo>
int same(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
int g(int&& x) { struct L {}; (void)x; return same(typeid(L).name(), "Z1gOiE1L"); }
int h(const int&& x, int& y) { struct M {}; (void)x; (void)y; return same(typeid(M).name(), "Z1hOKiRiE1M"); }
struct S { int f(S&&) && { struct N {}; return same(typeid(N).name(), "ZNO1S1fEOS_E1N"); } };
int main() { int i = 0; return g(1) + h(2, i) * 2 + S{}.f(S{}) * 4; }
