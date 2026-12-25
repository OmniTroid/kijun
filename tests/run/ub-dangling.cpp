// expect: undefined: use of an object outside its lifetime [basic.life]
int* f() { int x = 1; return &x; }
int main() { return *f(); }
