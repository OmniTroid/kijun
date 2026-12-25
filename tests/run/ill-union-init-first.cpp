// expect: ill-formed
// [dcl.init.aggr]/21 (example): the clause initializes the first member
union u { int a; const char* b; }; int main() { u e = { "asdf" }; return 0; }
