// expect: ill-formed
// [dcl.constexpr]/6: the constexpr pointer itself is const (`int* const`)
int g;
constexpr int* p = &g;
int main() { p = nullptr; return 0; }
