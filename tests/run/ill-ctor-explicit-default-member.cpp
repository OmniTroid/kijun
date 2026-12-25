// expect: ill-formed
// [dcl.init.aggr]/6, [over.match.ctor]/1: a member copy-initialized from {} by an explicit default constructor
struct S { explicit S() {} }; struct A { S s; int k; }; int main() { A a = {}; return a.k; }
