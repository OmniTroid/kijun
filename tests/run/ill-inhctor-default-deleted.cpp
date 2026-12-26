// expect: ill-formed
// [class.default.ctor]/2, [class.inhctor.init]/1 (the example's D1 e): D's implicitly declared default constructor
// is deleted, B having none
struct B { int v; B(int x) : v(x) { } };
struct D : B { using B::B; int x; };
int main() { D e; return 0; }
