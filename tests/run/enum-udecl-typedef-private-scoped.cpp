// expect: exit 1
// [enum.udecl]/1: as `enum-udecl-typedef-private-enumeration.cpp`, for a scoped enumeration, whose enumerators
// are no members of the class
class B { enum class E { a = 1 }; public: using T = E; };
using enum B::T;
int main() { return (int)a; }
