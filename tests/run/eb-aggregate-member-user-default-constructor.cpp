// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6.2 for a member: b.s copy-initialized from {} is value-initialized, by its user-provided default
// constructor, so default-initialized without zero-initialization ([dcl.init.general]/9.1); b.k, a scalar, is
// zero-initialized. Before S65 the whole aggregate was zeroed first and this returned 0.
struct S { int x; S() {} };
struct A { S s; int k; };
int main() { A b = {}; return b.k + b.s.x; }
