// expect: ill-formed
// [basic.lookup.general]/2: a function declared after its use at namespace scope is not found there
int main() { return f(); }
int f() { return 1; }
