// expect: ill-formed
// [enum.udecl]/1: `E::a` names an enumerator: the search of the enumeration's scope finds no type
enum E { a };
using enum E::a;
int main() {}
