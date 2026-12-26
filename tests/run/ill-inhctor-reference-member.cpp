// expect: ill-formed
// [class.inhctor.init]/1, [class.default.ctor]/2: a reference member without a default member initializer
struct B { B(int) { } };
struct D : B { using B::B; int& r; };
int main() { D d(1); return 0; }
