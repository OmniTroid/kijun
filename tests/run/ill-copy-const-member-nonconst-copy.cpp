// expect: ill-formed
// [class.copy.ctor]/7, /10 (S91, a bug since S8): the implicit copy constructor of `S` takes `S&` (`M` has only `M(M&)`), and
// is deleted: overload resolution for the const member `m` from the const glvalue `x.m` finds no viable constructor
struct M { int v = 1; M() {} M(M& o) : v(o.v) {} };
struct S { const M m; S() {} };
int main() { S a; S b = a; return b.m.v - 1; }
