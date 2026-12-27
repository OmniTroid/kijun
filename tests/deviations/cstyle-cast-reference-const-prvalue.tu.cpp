// [expr.cast]/4: (S&)CS{1} for `typedef const S CS;` is a static_cast to const S& binding the prvalue's temporary
// followed by a const_cast (CWG 2878, open)
struct S { int v; };
typedef const S CS;
int main() { S& r = (S&)CS{1}; return r.v - 1; }
