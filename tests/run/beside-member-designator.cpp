// expect: exit 5
// [dcl.init.aggr]/3.1: a designator names a non-static data member; the search in the class finds the data
// member, the member class of its name discarded ([basic.lookup.general]/4)
struct S { struct x { int v; }; int x; int y; };
int main() { S s{.x = 2, .y = 3}; return s.x + s.y; }
