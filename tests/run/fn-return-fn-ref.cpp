// expect: exit 6
// [dcl.fct]/1, [dcl.meaning.general]/8 (S93): a function returning a reference to function
int g(int x) { return x + 1; }
int (&k())(int) { return g; }
int main() { return k()(5); }
