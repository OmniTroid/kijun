// expect: ill-formed
// [namespace.udecl]/10 [I], [dcl.enum]/12: the unscoped enumerator G::a binds its name in the scope where the
// using-declaration names E::a: they potentially conflict
enum class E { a };
using E::a;
enum G { a };
int main() {}
