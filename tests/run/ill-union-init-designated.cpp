// expect: ill-formed
// [dcl.init.aggr]/21 (example): two designators for a union
union u { int a; const char* b; }; int main() { u g = { .a = 1, .b = "asdf" }; return 0; }
