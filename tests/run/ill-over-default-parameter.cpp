// expect: ill-formed
// [dcl.fct.default]/9 (example): the parameter a is found, and it is evaluated in the default argument
int a;
int f(int a, int b = a);
int main() { return 0; }
