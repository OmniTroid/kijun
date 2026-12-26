// expect: ill-formed
// [stmt.pre]/1: an init-statement is an expression-statement, a simple-declaration or an alias-declaration, not
// a using-enum-declaration
enum class E { a };
int main() { for (using enum E; ;) return 0; }
