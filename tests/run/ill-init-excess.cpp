// expect: ill-formed
// [dcl.init.aggr]/15: more clauses than elements
int main() { int a[2] = {1, 2, 3}; return a[0]; }
