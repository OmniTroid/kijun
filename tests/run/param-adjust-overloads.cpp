// expect: exit 21
// [dcl.fct]/5's example (S93): `void f(char[])` defines `void f(char*)`, and `void f(const char*)` is another overload
int f(char*);
int f(char[]) { return 1; }
int f(const char*) { return 20; }
int main() { char c[1] = {0}; const char* k = c; return f(c) + f(k); }
