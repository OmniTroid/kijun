// expect: ill-formed
// [dcl.constexpr]/1: a destructor defined constexpr, declared without the specifier
struct S { ~S(); };
constexpr S::~S() {}
int main() { return 0; }
