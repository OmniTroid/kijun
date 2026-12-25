// expect: exit 7
// [expr.ref]/8: an enumerator and a static data member named by class member access
struct O { enum { k = 4 }; static const int s = 3; };
int main() { O o; return o.k + o.s; }
