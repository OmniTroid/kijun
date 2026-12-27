// expect: undefined
// [dcl.type.cv]/4: a modification of a const parameter
int f(const int x) { const_cast<int&>(x) = 5; return x; }
int main() { return f(1); }
