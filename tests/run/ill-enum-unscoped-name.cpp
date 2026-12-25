// expect: ill-formed
// [dcl.enum]/12: a scoped enumerator is not declared in the enclosing scope
enum class E { a }; int main() { return static_cast<int>(a); }
