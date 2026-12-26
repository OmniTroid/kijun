// expect: ill-formed
// [namespace.udecl]/10: a variable declared after a using-enum-declaration naming an enumerator of its name in
// one block
enum class E { a };
void f() { using enum E; int a; }
int main() {}
