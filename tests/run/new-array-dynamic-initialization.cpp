// expect: exit 4
// [basic.start.static]/2, [expr.const.core]/2 (S64): a namespace-scope pointer initialized by an array new-expression is
// dynamically initialized, its storage never deallocated within the initializer's evaluation
int f();
int x = f();
int* p = new int[2]{1, 2};
int f() { return p == nullptr ? 1 : 0; }
int main() { return x + p[0] + p[1] - 1 + 1; }
