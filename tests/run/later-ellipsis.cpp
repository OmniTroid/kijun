// expect: not in the reference yet
// [dcl.fct]/3: a function with an ellipsis
int f(...) { return 1; }
int main() { return f(); }
