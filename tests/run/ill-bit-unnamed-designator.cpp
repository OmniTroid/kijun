// expect: ill-formed
// [class.bit]/2, [dcl.init.aggr]/4: an unnamed bit-field is not a member, so it takes no initializer
struct S { int a : 3; int : 4; int b : 3; }; int main() { S s = {1, 2, 3}; return s.a; }
