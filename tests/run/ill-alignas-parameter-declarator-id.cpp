// expect: ill-formed
// [dcl.align]/1, [dcl.meaning.general]/1 (S77): after a parameter's declarator-id it appertains to the parameter
void f(int x alignas(8)) {}
int main() { return 0; }
