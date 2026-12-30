// expect: undefined
// [basic.indet]/1, /2 (S63): a default-initialized int with dynamic storage duration has an indeterminate value
int main() { int* p = new int; int v = *p; delete p; return v; }
