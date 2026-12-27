// expect: ill-formed
// [dcl.constexpr]/6, [expr.assign]/1: a constexpr object is const
constexpr int a = 2;
int main() { a = 3; return a; }
