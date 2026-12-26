// expect: exit 0
// [enum.udecl]/1: a typedef-name designates its enumeration ([dcl.typedef]/1), in a block
enum class E { x = 1 };
typedef E F;
int main() { using enum F; return (int)x == 1 ? 0 : 1; }
