// expect: exit 0
// [class.member.lookup]/5: as probe 1 with `using E::a;` in each base class
enum class E { a = 1 };
struct B1 { using E::a; };
struct B2 { using E::a; };
struct D : B1, B2 {};
int main() { return (int)D::a == 1 ? 0 : 1; }
