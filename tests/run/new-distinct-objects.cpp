// expect: exit 1
// [basic.stc.dynamic.allocation]/2 (S63): two successful calls of a replaceable allocation function return different values
int main() { int* p = new int(1); int* q = new int(2); int r = p != q; delete p; delete q; return r; }
