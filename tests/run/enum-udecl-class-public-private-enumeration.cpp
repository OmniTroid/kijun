// expect: exit 1
// [namespace.udecl]/16, [class.access.general]/4: a public using-enum-declaration of a private member
// enumeration: the enumerators are named through the public using-declarators
class B { enum class E { a = 1 }; public: using enum E; };
int main() { return (int)B::a; }
