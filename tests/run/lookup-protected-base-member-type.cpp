// expect: exit 5
// [class.access.base]/5, [class.protected]/1: a protected member type of the base class is accessible
// in the derived class
class A { protected: typedef int T; };
struct B : A { T x = 2; T f() { T y = 3; return x + y; } };
int main() { B b; return b.f(); }
