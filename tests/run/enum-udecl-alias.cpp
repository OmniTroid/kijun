// expect: exit 0
// [enum.udecl]/1, example: a type alias designates its enumeration ([dcl.typedef]/2)
enum E { x = 1 };
using F = E;
using enum F;
int main() { return x == 1 ? 0 : 1; }
