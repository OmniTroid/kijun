// expect: exit 0
// [enum.udecl]/1, [class.access.base]/5: a protected member enumeration of a base class, accessible in the
// derived class's member-specification
class B { protected: enum E { a = 1 }; };
struct D : B { using enum B::E; int f() { return a; } };
int main() { D d; return d.f() == 1 ? 0 : 1; }
