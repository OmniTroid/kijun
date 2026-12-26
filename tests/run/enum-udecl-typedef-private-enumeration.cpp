// expect: exit 1
// [enum.udecl]/1, [namespace.udecl]/14 [I]: a public member typedef of a private member enumeration: the
// typedef-name is accessible, and the enumerators, named through the enumeration's scope, which no class
// search makes, are named with no further access check (MODEL.md 14)
class B { enum E { a = 1 }; public: using T = E; };
using enum B::T;
int main() { return a; }
