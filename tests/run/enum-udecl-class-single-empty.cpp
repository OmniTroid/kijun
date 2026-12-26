// expect: exit 0
// [enum.udecl]/2 [I]: a using-enum-declaration of an enumeration without enumerators is equivalent to no
// using-declaration; [class.mem.general]/4 does not list using-enum-declarations among the member-declarations
// that declare no member, read with /2 (MODEL.md 14; candidate Core issue)
enum class E {};
struct S { using enum E; };
using enum E;
int main() {}
