// expect: exit 9
// [dcl.fct]/5, [dcl.meaning.general]/3 (S93): a function declared at block scope with an array parameter is the function
// `void k(int*)`
int main() { void k(int a[2]); int x[2] = {0, 0}; k(x); return x[1]; }
void k(int* a) { a[1] = 9; }
