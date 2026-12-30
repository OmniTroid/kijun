// expect: erroneous: read of an uninitialized object [basic.indet]/2
// An element initialized by its initializer-clause through a user-provided constructor is not zero-initialized either
// ([dcl.init.aggr]/4.2: copy-initialized from the clause, T(int) leaves x without a value).
struct T { int x; T(int) {} };
int main() { T a[2] = {T(1), 2}; return a[1].x; }
