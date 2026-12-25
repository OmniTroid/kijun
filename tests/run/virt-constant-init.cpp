// expect: exit 3
// [basic.start.static]/2: a variable of a polymorphic class with an implicitly defined default
// constructor, which is constexpr ([class.default.ctor]/4), is constant-initialized, so its dynamic
// type is recorded before the dynamic initialization of x, defined before it, calls its virtual function
struct B { virtual int f() { return 3; } };
struct S { static B b; };
int g() { return S::b.f(); }
int x = g();
B S::b;
int main() { return x; }
