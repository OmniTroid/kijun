// expect: ill-formed
// [basic.scope.hiding]/1, [over.call.func]/3: a variable of the block hides the functions, so the
// call does not name a function
int f(int) { return 1; }
int f(double) { return 2; }
int main() { int f = 0; return f(1); }
