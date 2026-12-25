// expect: ill-formed
// [dcl.init.aggr]/3.1: the lookup set of a designator's identifier is a single non-static data
// member; here it is a member function
struct S { int x; int f() { return 0; } };
int main() { S s{.f = 1}; return s.x; }
