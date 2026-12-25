// expect: not in the reference yet
// [enum.udecl]: a using-enum-declaration
enum class E { a = 3 };
int main() { using enum E; return (int)a; }
