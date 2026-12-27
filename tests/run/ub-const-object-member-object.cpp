// expect: undefined
// [dcl.type.cv]/4: a modification of a const member of class type, after its constructor ended, in the constructor of the object it is a member of ([class.ctor.general]/4: its own construction is complete)
struct M { int x; M() : x(1) {} };
struct S { const M m; S() { const_cast<M&>(m).x = 7; } };
int main() { S s; return s.m.x; }
