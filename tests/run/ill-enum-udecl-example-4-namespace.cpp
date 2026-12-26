// expect: ill-formed
// [enum.udecl]/4 at namespace scope ([namespace.udecl]/10, second sentence)
enum class fruit { orange, apple };
enum class color { red, orange };
using enum fruit;
using enum color;
int main() {}
