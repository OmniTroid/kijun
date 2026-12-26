// expect: ill-formed
// [namespace.udecl]/8: D's two using-declarators both name A::operator=(int), the second through C's
// using-declarator (the search for operator= in C finds C's own assignment operators and those C's
// using-declarator names, A's)
struct A { A& operator=(int) { return *this; } };
struct C : A { using A::operator=; };
struct D : C { using A::operator=; using C::operator=; };
int main() { return 0; }
