// expect: not in the reference yet: line 3: a parameter of type pointer to or reference to an array is not in the reference yet
// [dcl.ref] (S93): a parameter of type reference to an array
int f(int (&a)[2]) { return a[1]; }
int main() { int x[2] = {1, 0}; return f(x); }
