// expect: ill-formed
// [expr.const.core]/2, [dcl.constexpr]/6 (S63): the constexpr variable's initializer leaves its new-expression's storage
// allocated
constexpr int* p = new int;
int main() { return 0; }
