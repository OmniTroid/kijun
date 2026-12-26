// expect: ill-formed
// [enum.udecl]/1: the search of an enumeration's scope for `E` finds no type ([basic.scope.enum]/1: only its
// enumerators)
enum class E { a };
int main() { using enum E::E; }
