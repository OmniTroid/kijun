// expect: exit 2
// [expr.static.cast]/5, [class.bit]/3: a reference to const bound to a bit-field binds to a temporary holding its
// value, extended by the reference; the bit-field's later value does not show
struct X { int bf : 3; int o; };
X x = {2, 0};
int main() { const int& r = static_cast<const int&>(x.bf); x.bf = 1; return r; }
