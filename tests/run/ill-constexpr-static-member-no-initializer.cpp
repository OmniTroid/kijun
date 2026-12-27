// expect: ill-formed
// [dcl.constexpr]/6: a constexpr static data member is initialized
struct S { static constexpr int n; };
int main() { return 0; }
