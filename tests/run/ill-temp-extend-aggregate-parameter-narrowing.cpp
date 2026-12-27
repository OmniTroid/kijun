// expect: ill-formed
// [dcl.init.list]/3.10, [dcl.init.aggr]/4.2: a parameter's reference member copy-list-initialized from 1.5 binds a
// temporary of type int initialized by a narrowing conversion
struct T5 { const int& r; };
int f(T5 t) { return t.r; }
int main() { return f(T5{1.5}); }
