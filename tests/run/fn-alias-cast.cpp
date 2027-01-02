// expect: exit 2
// [expr.static.cast]/4 (S93): a static_cast to a pointer to a function type named through a typedef-name
typedef int F(int);
int g(int x) { return x; }
int main() { F* p = static_cast<F*>(g); return p(2); }
