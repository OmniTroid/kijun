// expect: ill-formed
// [dcl.constexpr]/1: a typedef declaration declares neither a variable nor a function
constexpr typedef int I;
int main() { return 0; }
