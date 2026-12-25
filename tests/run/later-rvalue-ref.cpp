// expect: not in the reference yet
// [dcl.ref]: an rvalue reference variable
int main() { int&& r = 3; return r; }
