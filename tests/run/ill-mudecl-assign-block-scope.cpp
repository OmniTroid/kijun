// expect: ill-formed
// [namespace.udecl]/7: a using-declaration that names a class member other than an enumerator shall be a
// member-declaration; B's implicitly declared copy assignment operator is one
struct B { };
int main() { using B::operator=; return 0; }
