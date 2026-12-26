// [class.cdtor]/3, [expr.const.core]/2: during the initialization of D's base class B, `&p.x` forms a
// pointer to a direct non-static member of the member p, whose construction has not started
struct P { int x; };
struct B { const int* q; constexpr B(const int* p) : q(p) {} };
struct D : B { P p; constexpr D() : B(&p.x), p{4} {} };
constexpr D d;
int main() { return 0; }
