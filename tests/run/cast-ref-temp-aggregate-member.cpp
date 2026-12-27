// expect: exit 0
// [class.temporary]/6, [dcl.init.aggr]/5: a reference member of an aggregate bound to a static_cast's temporary, which
// persists for the lifetime of the reference member, the variable's (S44; before, a stop)
struct T { const int& r; };
int main() { T t{static_cast<const int&>(1)}; return t.r - 1; }
