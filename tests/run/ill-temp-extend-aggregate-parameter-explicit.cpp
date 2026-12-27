// expect: ill-formed
// [dcl.init.aggr]/4.2, [dcl.init.ref]/5.4.1, [over.match.copy]/1: a parameter's reference member to const E copy-
// initialized from 1, by E's explicit constructor, which copy-initialization does not consider
struct E { explicit E(int) {} };
struct T6 { const E& e; };
int f(T6) { return 0; }
int main() { return f(T6{1}); }
