// [basic.scope.pdecl]/1, [class.cdtor]/1, /3, [expr.const.core]/2: `&s.a` in s's own initializer forms
// a pointer to a non-static member of s before its constructor begins: not a constant expression
struct S { const int* p; int a; constexpr S(const int* q) : p(q), a(1) {} };
constexpr S s(&s.a);
int main() { return 0; }
