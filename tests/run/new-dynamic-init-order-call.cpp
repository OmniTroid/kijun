// expect: exit 4
// [basic.start.static]/2 (S63): a namespace-scope variable whose initializer creates an object with dynamic storage duration
// that it does not deallocate is dynamically initialized, after `z = f()`
int f();
int z = f();
int* p = new int(4);
int f() { return p ? *p : 0; }
int main() { return z * 10 + *p; }
