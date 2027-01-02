// expect: exit 2
// [basic.start.dynamic] (S93): a namespace-scope pointer to function initialized by a call of a function that is not
// constexpr returning one
int g(int x) { return x + 1; }
int (*h())(int) { return g; }
int (*p)(int) = h();
int y = p(1);
int main() { return y; }
