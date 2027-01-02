// expect: exit 12
// [dcl.fct]/5 (S93; before, a stop): a parameter of type "array of int" (`int a[2]`) is adjusted to "pointer to int":
// `sizeof(a)` is the pointer's size in the body
int f(int a[2]) { return a[1] + (int)sizeof(a); }
int main() { int x[2] = {3, 4}; return f(x); }
