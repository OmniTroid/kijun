// expect: ill-formed
// [enum.udecl]/4, example: two using-enum-declarations of a block that introduce two enumerators of one name
// conflict ([namespace.udecl]/10, second sentence)
enum class fruit { orange, apple };
enum class color { red, orange };
void f() {
  using enum fruit;             // OK
  using enum color;             // error: color::orange and fruit::orange conflict
}
int main() {}
