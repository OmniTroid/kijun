// [basic.scope.pdecl]/1, [class.cdtor]/1, /3, [expr.const.core]/2: a local's own initializer forms a
// pointer to its non-static member before its constructor begins, in a constant evaluation
struct S { const int* p; int a; constexpr S(const int* q) : p(q), a(1) {} };
constexpr int g() { S s(&s.a); return *s.p; }
constexpr int x = g();
int main() { return 0; }
