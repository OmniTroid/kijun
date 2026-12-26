// expect: ill-formed
// [namespace.udecl]/7: a using-declaration that names a class member other than an enumerator shall be
// a member-declaration; at namespace scope, a static data member
struct X { static int s; };
int X::s = 1;
using X::s;
int main() { return 0; }
