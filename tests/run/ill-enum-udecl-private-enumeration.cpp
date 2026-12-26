// expect: ill-formed
// [enum.udecl]/1, [class.access.general]/4: a private member enumeration named at namespace scope
class B { enum E { a = 1 }; };
using enum B::E;
int main() {}
