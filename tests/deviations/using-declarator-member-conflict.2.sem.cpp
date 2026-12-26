// expect: ill-formed
// [namespace.udecl]/10, [enum.udecl]/2: the enumerator E::a, named by the using-enum-declaration of S, and the
// data member S::a declared after it correspond and denote different entities
enum class E { a };
struct S { using enum E; int a; };
int main() {}
