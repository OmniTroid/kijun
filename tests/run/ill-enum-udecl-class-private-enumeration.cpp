// expect: ill-formed
// [enum.udecl]/1, [class.access.general]/4: the type-only lookup of `B::E` finds a private member enumeration,
// which cannot be named in the derived class
class B { enum class E { a = 1 }; };
struct D : B { using enum B::E; };
int main() {}
