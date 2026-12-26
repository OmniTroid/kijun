// expect: ill-formed
// [namespace.udecl]/3: the nested-name-specifier of a member using-declarator that does not name an
// enumerator names a base class of the current class
struct C { C& operator=(int) { return *this; } };
struct D { using C::operator=; };
int main() { return 0; }
