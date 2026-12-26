// expect: not in the reference yet
// [namespace.udecl]/2, [class.inhctor.init]: an inheriting constructor
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; };
int main() { D d(3); return d.v - 3; }
