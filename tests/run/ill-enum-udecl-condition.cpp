// expect: ill-formed
// [stmt.pre]/1: a using-enum-declaration is no init-statement or condition of an if statement
enum class E { a };
int main() { if (using enum E; true) return 0; }
