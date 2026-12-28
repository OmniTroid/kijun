// expect: not in the reference yet
// [class.bit]/1: a bit-field width calling a constexpr function
constexpr int f() { return 3; }
struct S { int b : f(); };
int main() { return 0; }
