// expect: ill-formed
// [enum.udecl]/4 in a class ([namespace.udecl]/10, second sentence)
enum class fruit { orange, apple };
enum class color { red, orange };
struct S { using enum fruit; using enum color; };
int main() {}
