// expect: exit 0
// [enum.udecl]/2, [namespace.udecl]/8: two using-enum-declarations of an enumeration without enumerators in a
// class name no declaration
enum class E {};
struct S { using enum E; using enum E; };
int main() {}
