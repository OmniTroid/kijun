// expect: exit 8
// [dcl.fct]/1, [dcl.meaning.general]/8 (S93): `int (*h(long))(int)` and a pointer to it, `int (*(*pp)(long))(int)`
int g(int x) { return x + 1; }
int (*h(long))(int) { return g; }
int (*(*pp)(long))(int) = h;
int main() { return pp(1)(7); }
