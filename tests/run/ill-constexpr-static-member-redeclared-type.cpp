// expect: ill-formed
// [basic.link]/11: the redundant redeclaration of a constexpr static data member has its type, const int
struct S { static constexpr int n = 5; };
int S::n;
int main() { return S::n; }
