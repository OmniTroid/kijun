// expect: ill-formed
// [dcl.init.aggr]/21 (example): a union is not initialized from a scalar
union u { int a; const char* b; }; int main() { u c = 1; return 0; }
