// expect: exit 0
// [enum.udecl]/1, example: type-only lookup for the using-enum-declarator finds the enumeration that the
// variable E hides in the block, and a type alias designates its enumeration
enum E { x };
void f() {
  int E;
  using enum E;                 // OK
  E = 0;
}
using F = E;
using enum F;                   // OK
int main() { f(); return x; }
