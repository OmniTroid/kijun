// expect: exit 12
// [class.union.anon]/2, [basic.start.static]/2: with a default member initializer, constant-initialized
int f() { static union { int n = 10; float x; }; return ++n; }
int main() { f(); return f(); }
