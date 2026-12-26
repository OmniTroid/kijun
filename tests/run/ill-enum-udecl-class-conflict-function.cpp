// expect: ill-formed
// [namespace.udecl]/10 in a class: a member function and the enumerator of its name
enum class E { a };
struct S { void a(); using enum E; };
int main() {}
