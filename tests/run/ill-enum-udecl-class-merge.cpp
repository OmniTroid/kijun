// expect: ill-formed
// [class.member.lookup]/5, /6: two base classes whose using-enum-declarations name enumerators of two
// enumerations of one name: the merge is invalid
enum class E { a = 1 };
enum class F { a = 2 };
struct B1 { using enum E; };
struct B2 { using enum F; };
struct D : B1, B2 {};
int main() { return (int)D::a; }
