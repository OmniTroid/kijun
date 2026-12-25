// expect: ill-formed
// [dcl.init.aggr]/21 (example): more than one explicitly initialized element
union u { int a; const char* b; }; int main() { u d = { 0, "asdf" }; return 0; }
