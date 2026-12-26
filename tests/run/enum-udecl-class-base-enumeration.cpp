// expect: exit 0
// [enum.udecl]/1, /2: a base class's member enumeration designated by `B::E` in the derived class
struct B { enum class E { a = 1 }; };
struct D : B { using enum B::E; int f() { return (int)a; } };
int main() { D d; return d.f() + (int)D::a == 2 ? 0 : 1; }
