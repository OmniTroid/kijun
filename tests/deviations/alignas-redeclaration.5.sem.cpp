// expect: ill-formed
// [dcl.align]/6: the definition of a const static data member initialized in its class, declared alignas(16) there, without it
struct S { alignas(16) static const int a = 1; };
const int S::a;
int main() { return S::a - 1; }
