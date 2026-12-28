// expect: not in the reference yet
// [class.static.data]/4: a const static data member initialized in its class by a call of a constexpr function
constexpr int f() { return 1; }
struct S { static const int x = f(); };
int main() { return S::x - 1; }
