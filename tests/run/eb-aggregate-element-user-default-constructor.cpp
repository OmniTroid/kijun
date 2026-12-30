// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/6.2: a[1], with no initializer-clause, is copy-initialized from an empty initializer list, so
// value-initialized ([dcl.init.list]/3.5); S has a user-provided default constructor, so it is default-initialized
// without zero-initialization ([dcl.init.general]/9.1), and x keeps its erroneous value ([basic.indet]/1). Before S65 the
// array was zeroed first and this returned 0.
struct S { int x; S() {} };
int main() { S a[2] = {S()}; return a[1].x; }
