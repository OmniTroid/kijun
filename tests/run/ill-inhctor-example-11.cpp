// expect: ill-formed
// [namespace.udecl]/11, its example: D1 d1(0) chooses between B1(int) and B2(int), both inherited, neither better
struct B1 { B1(int) { } };
struct B2 { B2(int) { } };
struct D1 : B1, B2 { using B1::B1; using B2::B2; };
D1 d1(0);
int main() { return 0; }
