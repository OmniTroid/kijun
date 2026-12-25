// expect: ill-formed
// [over.ics.list]/10 (example): narrowing does not affect the implicit conversion sequence of {1.5}
// to int; f(int) is selected and its initialization is ill-formed ([dcl.init.list]/7)
int f(int) { return 1; }
int f(int*) { return 2; }
int main() { return f({1.5}); }
