// expect: ill-formed: line 5: an explicit type conversion to a function type, which none of the conversions of [expr.cast]/4 gives
// [expr.cast]/4 (S93): a cast in cast notation to a function type named by a typedef-name
typedef int F(int);
int g(int x) { return x; }
int main() { (F)g; return 0; }
