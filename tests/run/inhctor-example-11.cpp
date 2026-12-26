// expect: exit 0
// [namespace.udecl]/11, its example: D2(int) hides B1(int) and B2(int), so D2 d2(0) calls D2::D2(int)
struct B1 { int b1; B1(int) : b1(1) { } B1() : b1(2) { } };
struct B2 { int b2; B2(int) : b2(1) { } B2() : b2(2) { } };
struct D2 : B1, B2 { using B1::B1; using B2::B2; D2(int) { b1 = 5; } };
D2 d2(0);
int main() { return d2.b1 == 5 && d2.b2 == 2 ? 0 : 1; }
