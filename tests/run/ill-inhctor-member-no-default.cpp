// expect: ill-formed
// [class.inhctor.init]/1 (the example's D2 f(1.0)): B1, a member's class, has no default constructor, so the
// defaulted default constructor that initializes the other parts would be deleted ([class.default.ctor]/2)
struct B1 { B1(int, int, int) { } };
struct B2 { B2(double) { } };
struct D2 : B2 { using B2::B2; B1 b; };
D2 f(1.0);
int main() { return 0; }
