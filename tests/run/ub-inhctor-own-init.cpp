// expect: undefined
// [basic.life]/7, [class.inhctor.init]/1: the argument d.get() is evaluated before any part of d is initialized,
// so the member function is called before the construction of d begins
struct B { int v; B(int x) : v(x) { } int get() { return 1; } };
struct D : B { using B::B; };
int main() { D d(d.get()); return d.v; }
