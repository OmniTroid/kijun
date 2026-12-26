// [class.cdtor]/1, /3, [expr.const.core]/2: `&q->x` forms a pointer to a direct non-static member of the
// member b, whose construction has not started: not a constant expression
struct B { int x; constexpr B() : x(1) {} };
struct C { const B* q; const int* r; B b; constexpr C() : q(&b), r(&q->x) {} };
constexpr C c;
int main() { return 0; }
