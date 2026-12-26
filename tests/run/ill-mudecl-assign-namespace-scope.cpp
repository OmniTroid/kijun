// expect: ill-formed
// [namespace.udecl]/7: a using-declaration that names a class member other than an enumerator shall be a
// member-declaration
struct B { B& operator=(int) { return *this; } };
using B::operator=;
int main() { return 0; }
