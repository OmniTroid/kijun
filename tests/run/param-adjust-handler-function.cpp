// expect: exit 3
// [except.handle]/2 (S93): a handler of function type through a typedef-name is adjusted to a pointer to function, which
// matches a thrown pointer to function
typedef int F(int);
int g(int x) { return x + 2; }
int main() { try { throw &g; } catch (F f) { return f(1); } return 0; }
