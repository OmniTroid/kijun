// expect: not in the reference yet
// [dcl.ref]: a parameter of rvalue reference type
int f(int&& x) { return x; }
int main() { return f(2); }
